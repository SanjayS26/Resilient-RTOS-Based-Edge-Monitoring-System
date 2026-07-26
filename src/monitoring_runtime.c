#include "monitoring_runtime.h"

#include <limits.h>
#include <stddef.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"

#include "app_tasks.h"
#include "runtime_metrics.h"

static QueueMetrics *queue_metrics_for(
    MonitoringState *state,
    QueueId queue_id
)
{
    if (queue_id == QUEUE_ID_SENSOR_DATA) {
        return &state->sensor_queue;
    }
    if (queue_id == QUEUE_ID_EVENT_LOGGING) {
        return &state->event_queue;
    }
    return NULL;
}

static bool take_monitoring_mutex(AppContext *app)
{
    return (app != NULL) && (app->monitoring_mutex != NULL) &&
           (xSemaphoreTake(
                app->monitoring_mutex,
                portMAX_DELAY) == pdTRUE);
}

static bool give_monitoring_mutex(AppContext *app)
{
    return xSemaphoreGive(app->monitoring_mutex) == pdTRUE;
}

bool monitoring_runtime_initialize(AppContext *app)
{
    if (app == NULL) {
        return false;
    }

    runtime_metrics_table_init(
        &app->monitoring.task_metrics,
        app->config.sensor_period_ms,
        app->config.task_control_poll_ms,
        app->config.task_control_poll_ms,
        app->config.watchdog_check_period_ms
    );
    queue_metrics_init(
        &app->monitoring.sensor_queue,
        QUEUE_ID_SENSOR_DATA,
        app->config.sensor_queue_length
    );
    queue_metrics_init(
        &app->monitoring.event_queue,
        QUEUE_ID_EVENT_LOGGING,
        app->config.event_queue_length
    );
    if (!load_controller_init(
            &app->monitoring.load_controller,
            &app->config.sensor_queue_load_thresholds,
            &app->config.event_queue_load_thresholds)) {
        return false;
    }
    app->monitoring.low_importance_event_sequence = 0U;
    app->monitoring.intentionally_suppressed_events = 0U;
    app->monitoring.critical_event_drop_count = 0U;
    return true;
}

bool monitoring_task_record_start(
    AppContext *app,
    TaskId task_id,
    uint64_t expected_start_ms,
    uint64_t actual_start_ms
)
{
    bool recorded;

    if (!take_monitoring_mutex(app)) {
        return false;
    }
    recorded = runtime_metrics_table_record_start(
        &app->monitoring.task_metrics,
        task_id,
        expected_start_ms,
        actual_start_ms,
        app->config.task_deadline_tolerance_ms
    );
    return give_monitoring_mutex(app) && recorded;
}

bool monitoring_task_record_finish(
    AppContext *app,
    TaskId task_id,
    uint64_t finish_ms
)
{
    bool recorded;

    if (!take_monitoring_mutex(app)) {
        return false;
    }
    recorded = runtime_metrics_table_record_finish(
        &app->monitoring.task_metrics,
        task_id,
        finish_ms
    );
    return give_monitoring_mutex(app) && recorded;
}

static bool record_queue_operation(
    AppContext *app,
    QueueId queue_id,
    QueueHandle_t queue,
    bool successful,
    bool is_send
)
{
    const UBaseType_t waiting = uxQueueMessagesWaiting(queue);
    const UBaseType_t spaces = uxQueueSpacesAvailable(queue);
    const uint64_t observed_capacity =
        (uint64_t)waiting + (uint64_t)spaces;
    QueueMetrics *metrics;

    if (!take_monitoring_mutex(app)) {
        return false;
    }

    metrics = queue_metrics_for(&app->monitoring, queue_id);
    if (metrics == NULL) {
        if (!give_monitoring_mutex(app)) {
            return false;
        }
        return false;
    }

    if ((observed_capacity > 0U) &&
        (observed_capacity <= UINT32_MAX)) {
        metrics->capacity = (uint32_t)observed_capacity;
    }

    if (is_send) {
        queue_metrics_record_send(
            metrics,
            successful,
            (uint32_t)waiting
        );
    } else {
        queue_metrics_record_receive(
            metrics,
            successful,
            (uint32_t)waiting
        );
    }
    return give_monitoring_mutex(app);
}

bool monitoring_queue_record_send(
    AppContext *app,
    QueueId queue_id,
    QueueHandle_t queue,
    bool successful
)
{
    if (queue == NULL) {
        return false;
    }
    return record_queue_operation(
        app,
        queue_id,
        queue,
        successful,
        true
    );
}

bool monitoring_queue_record_receive(
    AppContext *app,
    QueueId queue_id,
    QueueHandle_t queue,
    bool successful
)
{
    if (queue == NULL) {
        return false;
    }
    return record_queue_operation(
        app,
        queue_id,
        queue,
        successful,
        false
    );
}

bool monitoring_update_load_state(
    AppContext *app,
    LoadState *previous_state,
    LoadState *current_state,
    bool *changed
)
{
    if ((previous_state == NULL) || (current_state == NULL) ||
        (changed == NULL) ||
        !take_monitoring_mutex(app)) {
        return false;
    }

    *changed = load_controller_update(
        &app->monitoring.load_controller,
        queue_metrics_usage_percent(&app->monitoring.sensor_queue),
        queue_metrics_usage_percent(&app->monitoring.event_queue),
        previous_state
    );
    *current_state = app->monitoring.load_controller.state;

    if (!give_monitoring_mutex(app)) {
        return false;
    }
    return true;
}

LoadState monitoring_current_load_state(AppContext *app)
{
    LoadState state = LOAD_STATE_CRITICAL;

    if (!take_monitoring_mutex(app)) {
        return state;
    }
    state = app->monitoring.load_controller.state;
    if (!give_monitoring_mutex(app)) {
        return LOAD_STATE_CRITICAL;
    }
    return state;
}

bool monitoring_should_suppress_event(
    AppContext *app,
    EventImportance importance,
    bool *suppress
)
{
    if ((suppress == NULL) || !take_monitoring_mutex(app)) {
        return false;
    }

    if (importance == EVENT_IMPORTANCE_LOW) {
        app->monitoring.low_importance_event_sequence =
            saturating_increment_u64(
                app->monitoring.low_importance_event_sequence
            );
    }
    *suppress = load_policy_should_suppress(
        app->monitoring.load_controller.state,
        importance,
        app->monitoring.low_importance_event_sequence,
        app->config.high_load_sample_interval,
        app->config.critical_load_sample_interval
    );
    if (*suppress) {
        app->monitoring.intentionally_suppressed_events =
            saturating_increment_u64(
                app->monitoring.intentionally_suppressed_events
            );
    }

    if (!give_monitoring_mutex(app)) {
        return false;
    }
    return true;
}

bool monitoring_record_critical_event_drop(AppContext *app)
{
    if (!take_monitoring_mutex(app)) {
        return false;
    }
    app->monitoring.critical_event_drop_count =
        saturating_increment_u64(
            app->monitoring.critical_event_drop_count
        );
    return give_monitoring_mutex(app);
}

bool monitoring_snapshot(
    AppContext *app,
    MonitoringSnapshot *snapshot
)
{
    if ((snapshot == NULL) || !take_monitoring_mutex(app)) {
        return false;
    }
    *snapshot = app->monitoring;
    return give_monitoring_mutex(app);
}
