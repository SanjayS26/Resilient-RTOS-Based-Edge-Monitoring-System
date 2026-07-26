#ifndef HEARTBEAT_MONITOR_H
#define HEARTBEAT_MONITOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "system_types.h"

enum {
    MONITORED_TASK_COUNT = 3
};

typedef struct {
    TaskHeartbeat records[MONITORED_TASK_COUNT];
} HeartbeatTable;

void heartbeat_table_init(HeartbeatTable *table, uint64_t initial_time_ms);
bool heartbeat_table_update(
    HeartbeatTable *table,
    TaskId task_id,
    uint64_t timestamp_ms
);
bool heartbeat_table_get(
    const HeartbeatTable *table,
    TaskId task_id,
    TaskHeartbeat *heartbeat
);
bool heartbeat_table_set_health(
    HeartbeatTable *table,
    TaskId task_id,
    bool healthy
);
bool heartbeat_is_stale(
    const TaskHeartbeat *heartbeat,
    uint64_t current_time_ms,
    uint32_t timeout_ms
);

#endif
