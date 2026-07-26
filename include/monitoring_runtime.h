#ifndef MONITORING_RUNTIME_H
#define MONITORING_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "queue.h"

#include "load_manager.h"
#include "metrics_report.h"
#include "queue_metrics.h"
#include "system_types.h"

typedef struct AppContext AppContext;

bool monitoring_runtime_initialize(AppContext *app);
bool monitoring_task_record_start(
    AppContext *app,
    TaskId task_id,
    uint64_t expected_start_ms,
    uint64_t actual_start_ms
);
bool monitoring_task_record_finish(
    AppContext *app,
    TaskId task_id,
    uint64_t finish_ms
);
bool monitoring_queue_record_send(
    AppContext *app,
    QueueId queue_id,
    QueueHandle_t queue,
    bool successful
);
bool monitoring_queue_record_receive(
    AppContext *app,
    QueueId queue_id,
    QueueHandle_t queue,
    bool successful
);
bool monitoring_update_load_state(
    AppContext *app,
    LoadState *previous_state,
    LoadState *current_state,
    bool *changed
);
LoadState monitoring_current_load_state(AppContext *app);
bool monitoring_should_suppress_event(
    AppContext *app,
    EventImportance importance,
    bool *suppress
);
bool monitoring_record_critical_event_drop(AppContext *app);
bool monitoring_snapshot(
    AppContext *app,
    MonitoringSnapshot *snapshot
);

#endif
