#ifndef APP_RUNTIME_H
#define APP_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "app_tasks.h"

uint64_t app_runtime_ticks_to_ms(TickType_t ticks);
TickType_t app_runtime_ms_to_ticks(uint32_t milliseconds);
uint64_t app_runtime_current_time_ms(void);
bool app_runtime_update_heartbeat(
    AppContext *app,
    TaskId task_id,
    uint64_t timestamp_ms
);
bool app_runtime_evaluate_heartbeat(
    AppContext *app,
    TaskId task_id,
    uint64_t current_time_ms,
    uint32_t timeout_ms,
    TaskHeartbeat *heartbeat,
    bool *is_stale
);
bool app_runtime_is_safe_mode(AppContext *app);
bool app_runtime_enter_safe_mode(
    AppContext *app,
    TaskId reason_source,
    const char *reason
);
bool app_runtime_task_should_freeze(
    const AppContext *app,
    TaskId task_id,
    uint64_t current_time_ms
);
bool app_runtime_snapshot_system_state(
    AppContext *app,
    SystemState *state
);
bool app_runtime_shutdown_requested(AppContext *app);
bool app_runtime_request_shutdown(AppContext *app);

#endif
