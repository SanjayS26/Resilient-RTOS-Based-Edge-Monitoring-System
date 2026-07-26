#include "app_tasks.h"

#include <stdbool.h>
#include <stdio.h>

#include "app_runtime.h"
#include "event_queue.h"
#include "metrics_report.h"
#include "monitoring_runtime.h"
#include "task.h"

enum {
    FINAL_SUMMARY_LENGTH = 2048,
    METRICS_CONTROL_MAX_PERIOD_MS = 100
};

static void publish_load_transition(
    AppContext *app,
    uint64_t timestamp_ms,
    LoadState previous_state,
    LoadState current_state
)
{
    const EventSeverity severity =
        (current_state == LOAD_STATE_NORMAL)
        ? EVENT_SEVERITY_INFO
        : EVENT_SEVERITY_WARNING;

    if (!event_queue_publish(
            app,
            timestamp_ms,
            severity,
            EVENT_TYPE_LOAD_STATE,
            METRICS_TASK,
            "load_state=%s previous=%s",
            load_state_name(current_state),
            load_state_name(previous_state))) {
        event_queue_fallback(
            timestamp_ms,
            METRICS_TASK,
            severity,
            "load_state_transition_event_lost"
        );
    }
}

static void publish_periodic_metrics(
    AppContext *app,
    uint64_t timestamp_ms
)
{
    MonitoringSnapshot snapshot;
    SystemState system_state;
    char message[SYSTEM_EVENT_MESSAGE_LENGTH];

    if (!monitoring_snapshot(app, &snapshot) ||
        !app_runtime_snapshot_system_state(app, &system_state) ||
        !metrics_format_periodic_report(
            &snapshot,
            &system_state,
            message,
            sizeof(message))) {
        event_queue_fallback(
            timestamp_ms,
            METRICS_TASK,
            EVENT_SEVERITY_ERROR,
            "periodic_metrics_snapshot_failed"
        );
        return;
    }

    (void)event_queue_publish(
        app,
        timestamp_ms,
        EVENT_SEVERITY_INFO,
        EVENT_TYPE_METRICS_REPORT,
        METRICS_TASK,
        "%s",
        message
    );
}

static void print_final_summary(AppContext *app)
{
    MonitoringSnapshot snapshot;
    SystemState system_state;
    char summary[FINAL_SUMMARY_LENGTH];
    const uint64_t now_ms = app_runtime_current_time_ms();

    if (!monitoring_snapshot(app, &snapshot) ||
        !app_runtime_snapshot_system_state(app, &system_state) ||
        !metrics_format_final_summary(
            now_ms,
            &snapshot,
            &system_state,
            summary,
            sizeof(summary))) {
        event_queue_fallback(
            now_ms,
            METRICS_TASK,
            EVENT_SEVERITY_ERROR,
            "final_summary_generation_failed"
        );
        return;
    }

    if ((fprintf(stdout, "%s\n", summary) >= 0) &&
        (fflush(stdout) != 0)) {
        clearerr(stdout);
    }
}

static void perform_duration_shutdown(AppContext *app)
{
    if (!app_runtime_request_shutdown(app)) {
        event_queue_fallback(
            app_runtime_current_time_ms(),
            METRICS_TASK,
            EVENT_SEVERITY_ERROR,
            "shutdown_request_failed"
        );
    }

    vTaskDelay(app_runtime_ms_to_ticks(
        app->config.shutdown_grace_period_ms
    ));
    print_final_summary(app);
    vTaskEndScheduler();

    for (;;) {
        vTaskDelay(app_runtime_ms_to_ticks(
            app->config.shutdown_grace_period_ms
        ));
    }
}

void metrics_task(void *parameters)
{
    AppContext *app = (AppContext *)parameters;
    TickType_t last_wake_time;
    TickType_t control_period_ticks;
    uint32_t control_period_ms;
    uint64_t next_report_ms = 0U;

    configASSERT(app != NULL);
    control_period_ms = app->config.metrics_report_period_ms;
    if (control_period_ms > METRICS_CONTROL_MAX_PERIOD_MS) {
        control_period_ms = METRICS_CONTROL_MAX_PERIOD_MS;
    }
    if ((app->config.run_duration_ms > 0U) &&
        (control_period_ms > app->config.run_duration_ms)) {
        control_period_ms = app->config.run_duration_ms;
    }
    control_period_ticks = app_runtime_ms_to_ticks(control_period_ms);
    configASSERT(control_period_ticks > 0U);
    last_wake_time = xTaskGetTickCount();

    for (;;) {
        const uint64_t now_ms = app_runtime_current_time_ms();
        LoadState previous_state;
        LoadState current_state;
        bool load_changed;

        if (!monitoring_update_load_state(
                app,
                &previous_state,
                &current_state,
                &load_changed)) {
            event_queue_fallback(
                now_ms,
                METRICS_TASK,
                EVENT_SEVERITY_ERROR,
                "load_state_update_failed"
            );
        } else if (load_changed) {
            publish_load_transition(
                app,
                now_ms,
                previous_state,
                current_state
            );
        }

        if (now_ms >= next_report_ms) {
            publish_periodic_metrics(app, now_ms);
            next_report_ms = saturating_add_u64(
                now_ms,
                app->config.metrics_report_period_ms
            );
        }

        if ((app->config.run_duration_ms > 0U) &&
            (now_ms >= (uint64_t)app->config.run_duration_ms)) {
            perform_duration_shutdown(app);
        }

        vTaskDelayUntil(&last_wake_time, control_period_ticks);
    }
}
