#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "task.h"

#include "app_config.h"
#include "app_tasks.h"
#include "event_logger.h"
#include "heartbeat_monitor.h"
#include "load_manager.h"
#include "monitoring_runtime.h"
#include "sensor_simulator.h"
#include "system_state.h"
#include "system_types.h"

typedef struct {
    TaskHandle_t sensor;
    TaskHandle_t processing;
    TaskHandle_t logging;
    TaskHandle_t watchdog;
    TaskHandle_t metrics;
} ApplicationTaskHandles;

static void report_startup_failure(const char *message)
{
    if ((fprintf(stderr, "Startup error: %s\n", message) >= 0) &&
        (fflush(stderr) != 0)) {
        clearerr(stderr);
    }
}

static void destroy_resources(AppContext *app)
{
    if (app->sensor_queue != NULL) {
        vQueueDelete(app->sensor_queue);
        app->sensor_queue = NULL;
    }
    if (app->event_queue != NULL) {
        vQueueDelete(app->event_queue);
        app->event_queue = NULL;
    }
    if (app->heartbeat_mutex != NULL) {
        vSemaphoreDelete(app->heartbeat_mutex);
        app->heartbeat_mutex = NULL;
    }
    if (app->system_state_mutex != NULL) {
        vSemaphoreDelete(app->system_state_mutex);
        app->system_state_mutex = NULL;
    }
    if (app->monitoring_mutex != NULL) {
        vSemaphoreDelete(app->monitoring_mutex);
        app->monitoring_mutex = NULL;
    }
    if (app->shutdown_mutex != NULL) {
        vSemaphoreDelete(app->shutdown_mutex);
        app->shutdown_mutex = NULL;
    }
}

static bool create_resources(AppContext *app)
{
    app->sensor_queue = xQueueCreate(
        (UBaseType_t)app->config.sensor_queue_length,
        sizeof(SensorReading)
    );
    app->event_queue = xQueueCreate(
        (UBaseType_t)app->config.event_queue_length,
        sizeof(SystemEvent)
    );
    app->heartbeat_mutex = xSemaphoreCreateMutex();
    app->system_state_mutex = xSemaphoreCreateMutex();
    app->monitoring_mutex = xSemaphoreCreateMutex();
    app->shutdown_mutex = xSemaphoreCreateMutex();

    if ((app->sensor_queue == NULL) || (app->event_queue == NULL) ||
        (app->heartbeat_mutex == NULL) ||
        (app->system_state_mutex == NULL) ||
        (app->monitoring_mutex == NULL) ||
        (app->shutdown_mutex == NULL)) {
        destroy_resources(app);
        return false;
    }
    return true;
}

static void delete_created_tasks(ApplicationTaskHandles *handles)
{
    if (handles->sensor != NULL) {
        vTaskDelete(handles->sensor);
    }
    if (handles->processing != NULL) {
        vTaskDelete(handles->processing);
    }
    if (handles->logging != NULL) {
        vTaskDelete(handles->logging);
    }
    if (handles->watchdog != NULL) {
        vTaskDelete(handles->watchdog);
    }
    if (handles->metrics != NULL) {
        vTaskDelete(handles->metrics);
    }
}

static bool create_application_tasks(
    AppContext *app,
    ApplicationTaskHandles *handles
)
{
    if (xTaskCreate(
            logging_task,
            "Logging",
            APPLICATION_TASK_STACK_WORDS,
            app,
            LOGGING_TASK_PRIORITY,
            &handles->logging) != pdPASS) {
        return false;
    }

    if (xTaskCreate(
            processing_task,
            "Processing",
            APPLICATION_TASK_STACK_WORDS,
            app,
            PROCESSING_TASK_PRIORITY,
            &handles->processing) != pdPASS) {
        return false;
    }

    if (xTaskCreate(
            sensor_task,
            "Sensor",
            APPLICATION_TASK_STACK_WORDS,
            app,
            SENSOR_TASK_PRIORITY,
            &handles->sensor) != pdPASS) {
        return false;
    }

    if (xTaskCreate(
            watchdog_task,
            "Watchdog",
            APPLICATION_TASK_STACK_WORDS,
            app,
            WATCHDOG_TASK_PRIORITY,
            &handles->watchdog) != pdPASS) {
        return false;
    }

    if (xTaskCreate(
            metrics_task,
            "Metrics",
            APPLICATION_TASK_STACK_WORDS,
            app,
            METRICS_TASK_PRIORITY,
            &handles->metrics) != pdPASS) {
        return false;
    }
    return true;
}

int main(int argc, char *argv[])
{
    static AppContext app;
    ApplicationTaskHandles task_handles = {
        NULL, NULL, NULL, NULL, NULL
    };
    ArgumentParseResult parse_result;

    app_config_load_defaults(&app.config);
    parse_result = app_config_parse_arguments(argc, argv, &app.config);

    if (parse_result == ARGUMENTS_HELP_REQUESTED) {
        app_config_print_usage(argv[0]);
        return EXIT_SUCCESS;
    }
    if (parse_result != ARGUMENTS_OK) {
        app_config_print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    if (!sensor_simulator_init(
            &app.simulator,
            app.config.scenario,
            app.config.random_seed)) {
        report_startup_failure("sensor_simulator_initialization_failed");
        return EXIT_FAILURE;
    }
    if (!load_thresholds_are_valid(
            &app.config.sensor_queue_load_thresholds) ||
        !load_thresholds_are_valid(
            &app.config.event_queue_load_thresholds)) {
        report_startup_failure("invalid_load_threshold_configuration");
        return EXIT_FAILURE;
    }

    heartbeat_table_init(&app.heartbeat_table, 0U);
    system_state_init(&app.system_state);
    if (!monitoring_runtime_initialize(&app)) {
        report_startup_failure("monitoring_initialization_failed");
        return EXIT_FAILURE;
    }
    app.shutdown_requested = false;

    if (!create_resources(&app)) {
        report_startup_failure("queue_or_mutex_creation_failed");
        return EXIT_FAILURE;
    }

    if (!create_application_tasks(&app, &task_handles)) {
        delete_created_tasks(&task_handles);
        destroy_resources(&app);
        report_startup_failure("task_creation_failed");
        return EXIT_FAILURE;
    }

    if (printf(
            "edge_monitor starting scenario=%s seed=%lu period_ms=%lu "
            "processing_delay_ms=%lu logging_delay_ms=%lu "
            "duration_ms=%lu log_file=%s freeze_task=%s "
            "freeze_after_ms=%lu\n",
            simulation_scenario_name(app.config.scenario),
            (unsigned long)app.config.random_seed,
            (unsigned long)app.config.sensor_period_ms,
            (unsigned long)app.config.processing_delay_ms,
            (unsigned long)app.config.logging_delay_ms,
            (unsigned long)app.config.run_duration_ms,
            app.config.log_file_path,
            (app.config.freeze_task == TASK_ID_INVALID)
                ? "NONE"
                : task_id_name(app.config.freeze_task),
            (unsigned long)app.config.freeze_after_ms) < 0) {
        delete_created_tasks(&task_handles);
        destroy_resources(&app);
        report_startup_failure("startup_message_failed");
        return EXIT_FAILURE;
    }

    vTaskStartScheduler();
    if (app.shutdown_requested) {
        return EXIT_SUCCESS;
    }
    report_startup_failure("scheduler_returned_unexpectedly");
    return EXIT_FAILURE;
}

void vApplicationIdleHook(void)
{
    const struct timespec sleep_time = {
        .tv_sec = 0,
        .tv_nsec = 1000000L
    };

    (void)nanosleep(&sleep_time, NULL);
}

void vApplicationMallocFailedHook(void)
{
    vAssertCalled(__FILE__, __LINE__);
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void)task;
    if ((fprintf(
             stderr,
             "Stack overflow in task: %s\n",
             (task_name != NULL) ? task_name : "unknown") >= 0) &&
        (fflush(stderr) != 0)) {
        clearerr(stderr);
    }
    abort();
}

void vAssertCalled(const char *file, int line)
{
    if ((fprintf(
             stderr,
             "FreeRTOS assertion failed at %s:%d\n",
             file,
             line) >= 0) &&
        (fflush(stderr) != 0)) {
        clearerr(stderr);
    }
    abort();
}
