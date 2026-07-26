#include "heartbeat_monitor.h"

#include <limits.h>
#include <stddef.h>

static int heartbeat_index(TaskId task_id)
{
    switch (task_id) {
        case SENSOR_TASK:
            return 0;
        case PROCESSING_TASK:
            return 1;
        case LOGGING_TASK:
            return 2;
        case TASK_ID_INVALID:
        case WATCHDOG_TASK:
        case METRICS_TASK:
        case SYSTEM_TASK:
        case TASK_ID_COUNT:
        default:
            return -1;
    }
}

void heartbeat_table_init(HeartbeatTable *table, uint64_t initial_time_ms)
{
    static const TaskId task_ids[MONITORED_TASK_COUNT] = {
        SENSOR_TASK,
        PROCESSING_TASK,
        LOGGING_TASK
    };
    size_t index;

    if (table == NULL) {
        return;
    }

    for (index = 0U; index < (size_t)MONITORED_TASK_COUNT; ++index) {
        table->records[index] = (TaskHeartbeat) {
            .task_id = task_ids[index],
            .last_heartbeat_ms = initial_time_ms,
            .heartbeat_count = 0U,
            .healthy = true
        };
    }
}

bool heartbeat_table_update(
    HeartbeatTable *table,
    TaskId task_id,
    uint64_t timestamp_ms
)
{
    const int index = heartbeat_index(task_id);
    TaskHeartbeat *heartbeat;

    if ((table == NULL) || (index < 0)) {
        return false;
    }

    heartbeat = &table->records[(size_t)index];
    heartbeat->last_heartbeat_ms = timestamp_ms;
    if (heartbeat->heartbeat_count < UINT32_MAX) {
        ++heartbeat->heartbeat_count;
    }
    heartbeat->healthy = true;
    return true;
}

bool heartbeat_table_get(
    const HeartbeatTable *table,
    TaskId task_id,
    TaskHeartbeat *heartbeat
)
{
    const int index = heartbeat_index(task_id);

    if ((table == NULL) || (heartbeat == NULL) || (index < 0)) {
        return false;
    }

    *heartbeat = table->records[(size_t)index];
    return true;
}

bool heartbeat_table_set_health(
    HeartbeatTable *table,
    TaskId task_id,
    bool healthy
)
{
    const int index = heartbeat_index(task_id);

    if ((table == NULL) || (index < 0)) {
        return false;
    }

    table->records[(size_t)index].healthy = healthy;
    return true;
}

bool heartbeat_is_stale(
    const TaskHeartbeat *heartbeat,
    uint64_t current_time_ms,
    uint32_t timeout_ms
)
{
    uint64_t age_ms;

    if (heartbeat == NULL) {
        return true;
    }

    if (current_time_ms < heartbeat->last_heartbeat_ms) {
        return true;
    }

    age_ms = current_time_ms - heartbeat->last_heartbeat_ms;
    return age_ms >= (uint64_t)timeout_ms;
}
