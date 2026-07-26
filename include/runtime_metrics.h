#ifndef RUNTIME_METRICS_H
#define RUNTIME_METRICS_H

#include <stdbool.h>
#include <stdint.h>

#include "system_types.h"

enum {
    RUNTIME_METRIC_TASK_COUNT = 4
};

typedef struct {
    TaskId task_id;
    uint64_t expected_period_ms;
    uint64_t last_start_ms;
    uint64_t last_finish_ms;
    uint64_t last_execution_time_ms;
    uint64_t maximum_execution_time_ms;
    uint64_t minimum_execution_time_ms;
    uint64_t total_execution_time_ms;
    uint64_t execution_count;
    uint64_t deadline_miss_count;
    uint64_t maximum_start_delay_ms;
    uint64_t total_start_delay_ms;
} TaskRuntimeMetric;

typedef struct {
    TaskRuntimeMetric records[RUNTIME_METRIC_TASK_COUNT];
} RuntimeMetricsTable;

uint64_t saturating_add_u64(uint64_t value, uint64_t increment);
uint64_t saturating_increment_u64(uint64_t value);

void runtime_metric_init(
    TaskRuntimeMetric *metric,
    TaskId task_id,
    uint64_t expected_period_ms
);
bool runtime_metric_record_start(
    TaskRuntimeMetric *metric,
    uint64_t expected_start_ms,
    uint64_t actual_start_ms,
    uint64_t deadline_tolerance_ms
);
bool runtime_metric_record_finish(
    TaskRuntimeMetric *metric,
    uint64_t finish_ms
);
void runtime_metrics_table_init(
    RuntimeMetricsTable *table,
    uint64_t sensor_period_ms,
    uint64_t processing_period_ms,
    uint64_t logging_period_ms,
    uint64_t watchdog_period_ms
);
bool runtime_metrics_table_get(
    const RuntimeMetricsTable *table,
    TaskId task_id,
    TaskRuntimeMetric *metric
);
bool runtime_metrics_table_record_start(
    RuntimeMetricsTable *table,
    TaskId task_id,
    uint64_t expected_start_ms,
    uint64_t actual_start_ms,
    uint64_t deadline_tolerance_ms
);
bool runtime_metrics_table_record_finish(
    RuntimeMetricsTable *table,
    TaskId task_id,
    uint64_t finish_ms
);

#endif
