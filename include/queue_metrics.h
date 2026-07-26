#ifndef QUEUE_METRICS_H
#define QUEUE_METRICS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    QUEUE_ID_SENSOR_DATA = 0,
    QUEUE_ID_EVENT_LOGGING
} QueueId;

typedef struct {
    QueueId queue_id;
    uint32_t current_depth;
    uint32_t maximum_observed_depth;
    uint32_t capacity;
    uint64_t successful_send_count;
    uint64_t failed_send_count;
    uint64_t successful_receive_count;
    uint64_t dropped_item_count;
    uint64_t queue_full_occurrence_count;
} QueueMetrics;

typedef struct {
    uint64_t last_warning_ms;
    uint64_t accumulated_drop_count;
} QueueWarningAggregator;

void queue_metrics_init(
    QueueMetrics *metrics,
    QueueId queue_id,
    uint32_t capacity
);
void queue_metrics_observe_depth(
    QueueMetrics *metrics,
    uint32_t current_depth
);
void queue_metrics_record_send(
    QueueMetrics *metrics,
    bool successful,
    uint32_t current_depth
);
void queue_metrics_record_receive(
    QueueMetrics *metrics,
    bool successful,
    uint32_t current_depth
);
uint32_t queue_metrics_usage_percent(const QueueMetrics *metrics);
void queue_warning_aggregator_init(
    QueueWarningAggregator *aggregator,
    uint64_t initial_time_ms
);
bool queue_warning_aggregator_record_drop(
    QueueWarningAggregator *aggregator,
    uint64_t current_time_ms,
    uint64_t minimum_interval_ms,
    uint64_t *drops_since_warning
);

#endif
