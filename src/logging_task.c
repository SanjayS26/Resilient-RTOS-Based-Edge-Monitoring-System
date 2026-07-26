#include "app_tasks.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "app_runtime.h"
#include "event_logger.h"
#include "event_queue.h"
#include "monitoring_runtime.h"
#include "task.h"

enum {
    FORMATTED_EVENT_LENGTH = SYSTEM_EVENT_MESSAGE_LENGTH + 96
};

static FILE *open_log_file(const AppContext *app)
{
    FILE *file = fopen(app->config.log_file_path, "a");

    if (file != NULL) {
        if (setvbuf(file, NULL, _IOLBF, 0U) != 0) {
            event_queue_fallback(
                app_runtime_current_time_ms(),
                LOGGING_TASK,
                EVENT_SEVERITY_ERROR,
                "log_file_line_buffering_failed"
            );
        }
    } else {
        char message[SYSTEM_EVENT_MESSAGE_LENGTH];
        const int written = snprintf(
            message,
            sizeof(message),
            "log_file_open_failed path=%s error=%s",
            app->config.log_file_path,
            strerror(errno)
        );

        event_queue_fallback(
            app_runtime_current_time_ms(),
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            (written >= 0) ? message : "log_file_open_failed"
        );
    }

    return file;
}

static bool close_failed_log_file(FILE **file, const char *reason)
{
    const int close_result = fclose(*file);

    *file = NULL;
    event_queue_fallback(
        app_runtime_current_time_ms(),
        LOGGING_TASK,
        EVENT_SEVERITY_ERROR,
        reason
    );
    if (close_result != 0) {
        event_queue_fallback(
            app_runtime_current_time_ms(),
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            "log_file_close_failed"
        );
    }
    return false;
}

static bool write_terminal(const char *line)
{
    if (fprintf(stdout, "%s\n", line) < 0) {
        clearerr(stdout);
        event_queue_fallback(
            app_runtime_current_time_ms(),
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            "terminal_log_write_failed"
        );
        return false;
    }

    if (fflush(stdout) != 0) {
        clearerr(stdout);
        event_queue_fallback(
            app_runtime_current_time_ms(),
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            "terminal_log_flush_failed"
        );
        return false;
    }
    return true;
}

static bool write_log_file(
    FILE **file,
    const char *line,
    EventSeverity severity
)
{
    if (*file == NULL) {
        return false;
    }

    if (fprintf(*file, "%s\n", line) < 0) {
        clearerr(*file);
        return close_failed_log_file(file, "log_file_write_failed");
    }

    if (((severity == EVENT_SEVERITY_CRITICAL) ||
         (severity == EVENT_SEVERITY_ERROR)) &&
        (fflush(*file) != 0)) {
        clearerr(*file);
        return close_failed_log_file(file, "log_file_flush_failed");
    }
    return true;
}

static void log_event(
    FILE **file,
    const SystemEvent *event,
    uint64_t timestamp_ms
)
{
    char line[FORMATTED_EVENT_LENGTH];

    if (system_event_format(event, line, sizeof(line))) {
        (void)write_terminal(line);
        (void)write_log_file(file, line, event->severity);
    } else {
        event_queue_fallback(
            timestamp_ms,
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            "event_format_failed"
        );
    }
}

static void close_log_file_on_shutdown(
    AppContext *app,
    FILE **file
)
{
    SystemEvent event;
    BaseType_t receive_result;

    do {
        receive_result = xQueueReceive(
            app->event_queue,
            &event,
            0U
        );
        if (!monitoring_queue_record_receive(
                app,
                QUEUE_ID_EVENT_LOGGING,
                app->event_queue,
                receive_result == pdPASS)) {
            event_queue_fallback(
                app_runtime_current_time_ms(),
                LOGGING_TASK,
                EVENT_SEVERITY_ERROR,
                "shutdown_queue_metrics_update_failed"
            );
        }
        if (receive_result == pdPASS) {
            log_event(
                file,
                &event,
                app_runtime_current_time_ms()
            );
        }
    } while (receive_result == pdPASS);

    if (*file == NULL) {
        return;
    }

    if (fflush(*file) != 0) {
        clearerr(*file);
        event_queue_fallback(
            app_runtime_current_time_ms(),
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            "shutdown_log_flush_failed"
        );
    }
    if (fclose(*file) != 0) {
        event_queue_fallback(
            app_runtime_current_time_ms(),
            LOGGING_TASK,
            EVENT_SEVERITY_ERROR,
            "shutdown_log_close_failed"
        );
    }
    *file = NULL;
}

void logging_task(void *parameters)
{
    AppContext *app = (AppContext *)parameters;
    TickType_t poll_ticks;
    TickType_t workload_delay_ticks;
    TickType_t last_wake_time;
    FILE *log_file;

    configASSERT(app != NULL);
    configASSERT(app->event_queue != NULL);

    poll_ticks = app_runtime_ms_to_ticks(
        app->config.task_control_poll_ms
    );
    workload_delay_ticks = app_runtime_ms_to_ticks(
        app->config.logging_delay_ms
    );
    configASSERT(poll_ticks > 0U);

    log_file = open_log_file(app);
    last_wake_time = xTaskGetTickCount();

    for (;;) {
        SystemEvent event;
        const uint64_t now_ms = app_runtime_current_time_ms();
        const uint64_t expected_start_ms =
            app_runtime_ticks_to_ms(last_wake_time);

        if (app_runtime_shutdown_requested(app)) {
            close_log_file_on_shutdown(app, &log_file);
            vTaskDelete(NULL);
            continue;
        }

        if (app_runtime_task_should_freeze(app, LOGGING_TASK, now_ms)) {
            vTaskDelayUntil(&last_wake_time, poll_ticks);
            continue;
        }

        if (!monitoring_task_record_start(
                app,
                LOGGING_TASK,
                expected_start_ms,
                now_ms)) {
            event_queue_fallback(
                now_ms,
                LOGGING_TASK,
                EVENT_SEVERITY_ERROR,
                "logging_timing_start_failed"
            );
        }

        {
            const BaseType_t receive_result = xQueueReceive(
                app->event_queue,
                &event,
                0U
            );

            if (!monitoring_queue_record_receive(
                    app,
                    QUEUE_ID_EVENT_LOGGING,
                    app->event_queue,
                    receive_result == pdPASS)) {
                event_queue_fallback(
                    now_ms,
                    LOGGING_TASK,
                    EVENT_SEVERITY_ERROR,
                    "event_queue_receive_metrics_failed"
                );
            }

            if (receive_result == pdPASS) {
                log_event(&log_file, &event, now_ms);
            }
        }

        if (workload_delay_ticks > 0U) {
            vTaskDelay(workload_delay_ticks);
        }

        if (!app_runtime_update_heartbeat(
                app,
                LOGGING_TASK,
                app_runtime_current_time_ms())) {
            event_queue_fallback(
                app_runtime_current_time_ms(),
                LOGGING_TASK,
                EVENT_SEVERITY_ERROR,
                "logging_heartbeat_update_failed"
            );
        }
        if (!monitoring_task_record_finish(
                app,
                LOGGING_TASK,
                app_runtime_current_time_ms())) {
            event_queue_fallback(
                now_ms,
                LOGGING_TASK,
                EVENT_SEVERITY_ERROR,
                "logging_timing_finish_failed"
            );
        }
        vTaskDelayUntil(&last_wake_time, poll_ticks);
    }
}
