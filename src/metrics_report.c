#include "metrics_report.h"

#include <inttypes.h>
#include <stdio.h>

static const char *system_mode_name(SystemMode mode)
{
    return (mode == SYSTEM_MODE_SAFE) ? "SAFE" : "NORMAL";
}

static TaskRuntimeMetric metric_or_zero(
    const RuntimeMetricsTable *table,
    TaskId task_id
)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, task_id, 0U);
    (void)runtime_metrics_table_get(table, task_id, &metric);
    return metric;
}

uint64_t metrics_total_execution_count(
    const RuntimeMetricsTable *table
)
{
    uint64_t total = 0U;
    size_t index;

    if (table == NULL) {
        return 0U;
    }

    for (index = 0U;
         index < (size_t)RUNTIME_METRIC_TASK_COUNT;
         ++index) {
        total = saturating_add_u64(
            total,
            table->records[index].execution_count
        );
    }
    return total;
}

uint64_t metrics_total_deadline_misses(
    const RuntimeMetricsTable *table
)
{
    uint64_t total = 0U;
    size_t index;

    if (table == NULL) {
        return 0U;
    }

    for (index = 0U;
         index < (size_t)RUNTIME_METRIC_TASK_COUNT;
         ++index) {
        total = saturating_add_u64(
            total,
            table->records[index].deadline_miss_count
        );
    }
    return total;
}

bool metrics_format_periodic_report(
    const MonitoringSnapshot *snapshot,
    const SystemState *system_state,
    char *destination,
    size_t destination_size
)
{
    TaskRuntimeMetric sensor;
    TaskRuntimeMetric processing;
    TaskRuntimeMetric logging;
    TaskRuntimeMetric watchdog;
    int written;

    if ((snapshot == NULL) || (system_state == NULL) ||
        (destination == NULL) || (destination_size == 0U)) {
        return false;
    }

    sensor = metric_or_zero(&snapshot->task_metrics, SENSOR_TASK);
    processing = metric_or_zero(
        &snapshot->task_metrics,
        PROCESSING_TASK
    );
    logging = metric_or_zero(&snapshot->task_metrics, LOGGING_TASK);
    watchdog = metric_or_zero(&snapshot->task_metrics, WATCHDOG_TASK);

    written = snprintf(
        destination,
        destination_size,
        "mode=%s load=%s sensor_queue=%" PRIu32 "/%" PRIu32
        " max=%" PRIu32 " dropped=%" PRIu64
        " event_queue=%" PRIu32 "/%" PRIu32
        " max=%" PRIu32 " dropped=%" PRIu64
        " suppressed=%" PRIu64 " critical_lost=%" PRIu64
        " deadline_misses=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64
        " max_exec_ms=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64
        " max_start_delay_ms=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64,
        system_mode_name(system_state->mode),
        load_state_name(snapshot->load_controller.state),
        snapshot->sensor_queue.current_depth,
        snapshot->sensor_queue.capacity,
        snapshot->sensor_queue.maximum_observed_depth,
        snapshot->sensor_queue.dropped_item_count,
        snapshot->event_queue.current_depth,
        snapshot->event_queue.capacity,
        snapshot->event_queue.maximum_observed_depth,
        snapshot->event_queue.dropped_item_count,
        snapshot->intentionally_suppressed_events,
        snapshot->critical_event_drop_count,
        sensor.deadline_miss_count,
        processing.deadline_miss_count,
        logging.deadline_miss_count,
        watchdog.deadline_miss_count,
        sensor.maximum_execution_time_ms,
        processing.maximum_execution_time_ms,
        logging.maximum_execution_time_ms,
        watchdog.maximum_execution_time_ms,
        sensor.maximum_start_delay_ms,
        processing.maximum_start_delay_ms,
        logging.maximum_start_delay_ms,
        watchdog.maximum_start_delay_ms
    );

    return (written >= 0) && ((size_t)written < destination_size);
}

bool metrics_format_final_summary(
    uint64_t total_runtime_ms,
    const MonitoringSnapshot *snapshot,
    const SystemState *system_state,
    char *destination,
    size_t destination_size
)
{
    TaskRuntimeMetric sensor;
    TaskRuntimeMetric processing;
    TaskRuntimeMetric logging;
    TaskRuntimeMetric watchdog;
    int written;

    if ((snapshot == NULL) || (system_state == NULL) ||
        (destination == NULL) || (destination_size == 0U)) {
        return false;
    }

    sensor = metric_or_zero(&snapshot->task_metrics, SENSOR_TASK);
    processing = metric_or_zero(
        &snapshot->task_metrics,
        PROCESSING_TASK
    );
    logging = metric_or_zero(&snapshot->task_metrics, LOGGING_TASK);
    watchdog = metric_or_zero(&snapshot->task_metrics, WATCHDOG_TASK);

    written = snprintf(
        destination,
        destination_size,
        "FINAL_SUMMARY runtime_ms=%" PRIu64 " mode=%s load=%s"
        " executions=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64
        " deadline_misses=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64
        " max_exec_ms=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64
        " max_start_delay_ms=S:%" PRIu64 ",P:%" PRIu64
        ",L:%" PRIu64 ",W:%" PRIu64
        " sensor_queue_max=%" PRIu32
        " sensor_send_failures=%" PRIu64
        " sensor_readings_dropped=%" PRIu64
        " event_queue_max=%" PRIu32
        " event_send_failures=%" PRIu64
        " events_dropped=%" PRIu64
        " suppressed=%" PRIu64
        " critical_events_lost=%" PRIu64
        " safe_mode_entered=%s safe_mode_reason=\"%s\"",
        total_runtime_ms,
        system_mode_name(system_state->mode),
        load_state_name(snapshot->load_controller.state),
        sensor.execution_count,
        processing.execution_count,
        logging.execution_count,
        watchdog.execution_count,
        sensor.deadline_miss_count,
        processing.deadline_miss_count,
        logging.deadline_miss_count,
        watchdog.deadline_miss_count,
        sensor.maximum_execution_time_ms,
        processing.maximum_execution_time_ms,
        logging.maximum_execution_time_ms,
        watchdog.maximum_execution_time_ms,
        sensor.maximum_start_delay_ms,
        processing.maximum_start_delay_ms,
        logging.maximum_start_delay_ms,
        watchdog.maximum_start_delay_ms,
        snapshot->sensor_queue.maximum_observed_depth,
        snapshot->sensor_queue.failed_send_count,
        snapshot->sensor_queue.dropped_item_count,
        snapshot->event_queue.maximum_observed_depth,
        snapshot->event_queue.failed_send_count,
        snapshot->event_queue.dropped_item_count,
        snapshot->intentionally_suppressed_events,
        snapshot->critical_event_drop_count,
        (system_state->mode == SYSTEM_MODE_SAFE) ? "true" : "false",
        (system_state->reason[0] != '\0')
            ? system_state->reason
            : "none"
    );

    return (written >= 0) && ((size_t)written < destination_size);
}
