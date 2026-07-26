#include "queue_metrics.h"

#include <stddef.h>

#include "runtime_metrics.h"

void queue_metrics_init(
    QueueMetrics *metrics,
    QueueId queue_id,
    uint32_t capacity
)
{
    if (metrics == NULL) {
        return;
    }

    *metrics = (QueueMetrics) {
        .queue_id = queue_id,
        .current_depth = 0U,
        .maximum_observed_depth = 0U,
        .capacity = capacity,
        .successful_send_count = 0U,
        .failed_send_count = 0U,
        .successful_receive_count = 0U,
        .dropped_item_count = 0U,
        .queue_full_occurrence_count = 0U
    };
}

void queue_metrics_observe_depth(
    QueueMetrics *metrics,
    uint32_t current_depth
)
{
    if (metrics == NULL) {
        return;
    }

    if (current_depth > metrics->capacity) {
        current_depth = metrics->capacity;
    }
    metrics->current_depth = current_depth;
    if (current_depth > metrics->maximum_observed_depth) {
        metrics->maximum_observed_depth = current_depth;
    }
}

void queue_metrics_record_send(
    QueueMetrics *metrics,
    bool successful,
    uint32_t current_depth
)
{
    if (metrics == NULL) {
        return;
    }

    queue_metrics_observe_depth(metrics, current_depth);
    if (successful) {
        metrics->successful_send_count = saturating_increment_u64(
            metrics->successful_send_count
        );
    } else {
        metrics->failed_send_count = saturating_increment_u64(
            metrics->failed_send_count
        );
        metrics->dropped_item_count = saturating_increment_u64(
            metrics->dropped_item_count
        );
        metrics->queue_full_occurrence_count = saturating_increment_u64(
            metrics->queue_full_occurrence_count
        );
    }
}

void queue_metrics_record_receive(
    QueueMetrics *metrics,
    bool successful,
    uint32_t current_depth
)
{
    if (metrics == NULL) {
        return;
    }

    queue_metrics_observe_depth(metrics, current_depth);
    if (successful) {
        metrics->successful_receive_count = saturating_increment_u64(
            metrics->successful_receive_count
        );
    }
}

uint32_t queue_metrics_usage_percent(const QueueMetrics *metrics)
{
    if ((metrics == NULL) || (metrics->capacity == 0U)) {
        return 0U;
    }

    return (uint32_t)(
        ((uint64_t)metrics->current_depth * 100U) /
        (uint64_t)metrics->capacity
    );
}

void queue_warning_aggregator_init(
    QueueWarningAggregator *aggregator,
    uint64_t initial_time_ms
)
{
    if (aggregator == NULL) {
        return;
    }

    aggregator->last_warning_ms = initial_time_ms;
    aggregator->accumulated_drop_count = 0U;
}

bool queue_warning_aggregator_record_drop(
    QueueWarningAggregator *aggregator,
    uint64_t current_time_ms,
    uint64_t minimum_interval_ms,
    uint64_t *drops_since_warning
)
{
    if ((aggregator == NULL) || (drops_since_warning == NULL)) {
        return false;
    }

    aggregator->accumulated_drop_count = saturating_increment_u64(
        aggregator->accumulated_drop_count
    );

    if (current_time_ms < aggregator->last_warning_ms) {
        aggregator->last_warning_ms = current_time_ms;
        return false;
    }
    if ((current_time_ms - aggregator->last_warning_ms) <
        minimum_interval_ms) {
        return false;
    }

    *drops_since_warning = aggregator->accumulated_drop_count;
    aggregator->accumulated_drop_count = 0U;
    aggregator->last_warning_ms = current_time_ms;
    return true;
}
