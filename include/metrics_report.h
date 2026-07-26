#ifndef METRICS_REPORT_H
#define METRICS_REPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "load_manager.h"
#include "queue_metrics.h"
#include "runtime_metrics.h"
#include "system_types.h"

typedef struct {
    RuntimeMetricsTable task_metrics;
    QueueMetrics sensor_queue;
    QueueMetrics event_queue;
    LoadController load_controller;
    uint64_t low_importance_event_sequence;
    uint64_t intentionally_suppressed_events;
    uint64_t critical_event_drop_count;
} MonitoringState;

typedef MonitoringState MonitoringSnapshot;

uint64_t metrics_total_execution_count(
    const RuntimeMetricsTable *table
);
uint64_t metrics_total_deadline_misses(
    const RuntimeMetricsTable *table
);
bool metrics_format_periodic_report(
    const MonitoringSnapshot *snapshot,
    const SystemState *system_state,
    char *destination,
    size_t destination_size
);
bool metrics_format_final_summary(
    uint64_t total_runtime_ms,
    const MonitoringSnapshot *snapshot,
    const SystemState *system_state,
    char *destination,
    size_t destination_size
);

#endif
