#include "runtime_metrics.h"

#include <limits.h>
#include <stddef.h>

static int runtime_metric_index(TaskId task_id)
{
    switch (task_id) {
        case SENSOR_TASK:
            return 0;
        case PROCESSING_TASK:
            return 1;
        case LOGGING_TASK:
            return 2;
        case WATCHDOG_TASK:
            return 3;
        case TASK_ID_INVALID:
        case METRICS_TASK:
        case SYSTEM_TASK:
        case TASK_ID_COUNT:
        default:
            return -1;
    }
}

uint64_t saturating_add_u64(uint64_t value, uint64_t increment)
{
    if (UINT64_MAX - value < increment) {
        return UINT64_MAX;
    }
    return value + increment;
}

uint64_t saturating_increment_u64(uint64_t value)
{
    return saturating_add_u64(value, 1U);
}

void runtime_metric_init(
    TaskRuntimeMetric *metric,
    TaskId task_id,
    uint64_t expected_period_ms
)
{
    if (metric == NULL) {
        return;
    }

    *metric = (TaskRuntimeMetric) {
        .task_id = task_id,
        .expected_period_ms = expected_period_ms,
        .last_start_ms = 0U,
        .last_finish_ms = 0U,
        .last_execution_time_ms = 0U,
        .maximum_execution_time_ms = 0U,
        .minimum_execution_time_ms = 0U,
        .total_execution_time_ms = 0U,
        .execution_count = 0U,
        .deadline_miss_count = 0U,
        .maximum_start_delay_ms = 0U,
        .total_start_delay_ms = 0U
    };
}

bool runtime_metric_record_start(
    TaskRuntimeMetric *metric,
    uint64_t expected_start_ms,
    uint64_t actual_start_ms,
    uint64_t deadline_tolerance_ms
)
{
    uint64_t start_delay_ms = 0U;

    if (metric == NULL) {
        return false;
    }

    if (actual_start_ms > expected_start_ms) {
        start_delay_ms = actual_start_ms - expected_start_ms;
    }

    metric->last_start_ms = actual_start_ms;
    metric->total_start_delay_ms = saturating_add_u64(
        metric->total_start_delay_ms,
        start_delay_ms
    );
    if (start_delay_ms > metric->maximum_start_delay_ms) {
        metric->maximum_start_delay_ms = start_delay_ms;
    }
    if (start_delay_ms > deadline_tolerance_ms) {
        metric->deadline_miss_count = saturating_increment_u64(
            metric->deadline_miss_count
        );
    }
    return true;
}

bool runtime_metric_record_finish(
    TaskRuntimeMetric *metric,
    uint64_t finish_ms
)
{
    uint64_t execution_time_ms;

    if ((metric == NULL) || (finish_ms < metric->last_start_ms)) {
        return false;
    }

    execution_time_ms = finish_ms - metric->last_start_ms;
    metric->last_finish_ms = finish_ms;
    metric->last_execution_time_ms = execution_time_ms;
    if (execution_time_ms > metric->maximum_execution_time_ms) {
        metric->maximum_execution_time_ms = execution_time_ms;
    }
    if ((metric->execution_count == 0U) ||
        (execution_time_ms < metric->minimum_execution_time_ms)) {
        metric->minimum_execution_time_ms = execution_time_ms;
    }
    metric->total_execution_time_ms = saturating_add_u64(
        metric->total_execution_time_ms,
        execution_time_ms
    );
    metric->execution_count = saturating_increment_u64(
        metric->execution_count
    );
    return true;
}

void runtime_metrics_table_init(
    RuntimeMetricsTable *table,
    uint64_t sensor_period_ms,
    uint64_t processing_period_ms,
    uint64_t logging_period_ms,
    uint64_t watchdog_period_ms
)
{
    if (table == NULL) {
        return;
    }

    runtime_metric_init(
        &table->records[0],
        SENSOR_TASK,
        sensor_period_ms
    );
    runtime_metric_init(
        &table->records[1],
        PROCESSING_TASK,
        processing_period_ms
    );
    runtime_metric_init(
        &table->records[2],
        LOGGING_TASK,
        logging_period_ms
    );
    runtime_metric_init(
        &table->records[3],
        WATCHDOG_TASK,
        watchdog_period_ms
    );
}

bool runtime_metrics_table_get(
    const RuntimeMetricsTable *table,
    TaskId task_id,
    TaskRuntimeMetric *metric
)
{
    const int index = runtime_metric_index(task_id);

    if ((table == NULL) || (metric == NULL) || (index < 0)) {
        return false;
    }
    *metric = table->records[(size_t)index];
    return true;
}

bool runtime_metrics_table_record_start(
    RuntimeMetricsTable *table,
    TaskId task_id,
    uint64_t expected_start_ms,
    uint64_t actual_start_ms,
    uint64_t deadline_tolerance_ms
)
{
    const int index = runtime_metric_index(task_id);

    if ((table == NULL) || (index < 0)) {
        return false;
    }
    return runtime_metric_record_start(
        &table->records[(size_t)index],
        expected_start_ms,
        actual_start_ms,
        deadline_tolerance_ms
    );
}

bool runtime_metrics_table_record_finish(
    RuntimeMetricsTable *table,
    TaskId task_id,
    uint64_t finish_ms
)
{
    const int index = runtime_metric_index(task_id);

    if ((table == NULL) || (index < 0)) {
        return false;
    }
    return runtime_metric_record_finish(
        &table->records[(size_t)index],
        finish_ms
    );
}
