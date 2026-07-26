#include "app_tasks.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "app_runtime.h"
#include "event_logger.h"
#include "event_queue.h"
#include "monitoring_runtime.h"
#include "task.h"

static const TaskId MONITORED_TASKS[MONITORED_TASK_COUNT] = {
    SENSOR_TASK,
    PROCESSING_TASK,
    LOGGING_TASK
};

static uint32_t heartbeat_timeout_for(
    const AppConfig *config,
    TaskId task_id
)
{
    switch (task_id) {
        case SENSOR_TASK:
            return config->sensor_heartbeat_timeout_ms;
        case PROCESSING_TASK:
            return config->processing_heartbeat_timeout_ms;
        case LOGGING_TASK:
            return config->logging_heartbeat_timeout_ms;
        case TASK_ID_INVALID:
        case WATCHDOG_TASK:
        case METRICS_TASK:
        case SYSTEM_TASK:
        case TASK_ID_COUNT:
        default:
            return 0U;
    }
}

static uint64_t heartbeat_age_ms(
    const TaskHeartbeat *heartbeat,
    uint64_t now_ms
)
{
    if (now_ms < heartbeat->last_heartbeat_ms) {
        return UINT64_MAX;
    }
    return now_ms - heartbeat->last_heartbeat_ms;
}

static void report_watchdog_failure(
    AppContext *app,
    TaskId failed_task,
    uint64_t now_ms,
    uint64_t age_ms,
    uint32_t timeout_ms
)
{
    char reason[SYSTEM_MODE_REASON_LENGTH];
    const int written = snprintf(
        reason,
        sizeof(reason),
        "watchdog_timeout task=%s age_ms=%" PRIu64 " timeout_ms=%" PRIu32,
        task_id_name(failed_task),
        age_ms,
        timeout_ms
    );
    const char *safe_reason =
        (written >= 0) ? reason : "watchdog_timeout";

    if (failed_task == LOGGING_TASK) {
        event_queue_fallback(
            now_ms,
            WATCHDOG_TASK,
            EVENT_SEVERITY_CRITICAL,
            safe_reason
        );
    }

    (void)event_queue_publish(
        app,
        now_ms,
        EVENT_SEVERITY_CRITICAL,
        EVENT_TYPE_WATCHDOG_FAILURE,
        WATCHDOG_TASK,
        "%s",
        safe_reason
    );

    if ((failed_task == SENSOR_TASK) ||
        (failed_task == PROCESSING_TASK)) {
        if (app_runtime_enter_safe_mode(app, failed_task, safe_reason)) {
            (void)event_queue_publish(
                app,
                now_ms,
                EVENT_SEVERITY_CRITICAL,
                EVENT_TYPE_SAFE_MODE,
                WATCHDOG_TASK,
                "system_mode=SAFE reason=\"%s\"",
                safe_reason
            );
            event_queue_fallback(
                now_ms,
                WATCHDOG_TASK,
                EVENT_SEVERITY_CRITICAL,
                "SYSTEM ENTERED SAFE MODE"
            );
        }
    }
}

void watchdog_task(void *parameters)
{
    AppContext *app = (AppContext *)parameters;
    bool failure_reported[MONITORED_TASK_COUNT] = { false, false, false };
    TickType_t last_wake_time;
    TickType_t check_period_ticks;

    configASSERT(app != NULL);

    check_period_ticks = app_runtime_ms_to_ticks(
        app->config.watchdog_check_period_ms
    );
    configASSERT(check_period_ticks > 0U);
    last_wake_time = xTaskGetTickCount();

    for (;;) {
        const uint64_t now_ms = app_runtime_current_time_ms();
        const uint64_t expected_start_ms =
            app_runtime_ticks_to_ms(last_wake_time);
        size_t index;

        if (app_runtime_shutdown_requested(app)) {
            vTaskDelete(NULL);
            continue;
        }
        if (!monitoring_task_record_start(
                app,
                WATCHDOG_TASK,
                expected_start_ms,
                now_ms)) {
            event_queue_fallback(
                now_ms,
                WATCHDOG_TASK,
                EVENT_SEVERITY_ERROR,
                "watchdog_timing_start_failed"
            );
        }

        for (index = 0U; index < (size_t)MONITORED_TASK_COUNT; ++index) {
            TaskHeartbeat heartbeat;
            bool is_stale;
            const TaskId task_id = MONITORED_TASKS[index];
            const uint32_t timeout_ms = heartbeat_timeout_for(
                &app->config,
                task_id
            );

            if (!app_runtime_evaluate_heartbeat(
                    app,
                    task_id,
                    now_ms,
                    timeout_ms,
                    &heartbeat,
                    &is_stale)) {
                event_queue_fallback(
                    now_ms,
                    WATCHDOG_TASK,
                    EVENT_SEVERITY_ERROR,
                    "heartbeat_snapshot_failed"
                );
                continue;
            }

            if (is_stale) {
                const uint64_t age_ms = heartbeat_age_ms(
                    &heartbeat,
                    now_ms
                );

                if (!failure_reported[index]) {
                    report_watchdog_failure(
                        app,
                        task_id,
                        now_ms,
                        age_ms,
                        timeout_ms
                    );
                    failure_reported[index] = true;
                }
            } else {
                failure_reported[index] = false;
            }
        }

        if (!monitoring_task_record_finish(
                app,
                WATCHDOG_TASK,
                app_runtime_current_time_ms())) {
            event_queue_fallback(
                now_ms,
                WATCHDOG_TASK,
                EVENT_SEVERITY_ERROR,
                "watchdog_timing_finish_failed"
            );
        }
        vTaskDelayUntil(&last_wake_time, check_period_ticks);
    }
}
