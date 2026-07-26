#ifndef LOAD_MANAGER_H
#define LOAD_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#include "system_types.h"

typedef enum {
    LOAD_STATE_NORMAL = 0,
    LOAD_STATE_HIGH,
    LOAD_STATE_CRITICAL
} LoadState;

typedef enum {
    EVENT_IMPORTANCE_LOW = 0,
    EVENT_IMPORTANCE_MEDIUM,
    EVENT_IMPORTANCE_HIGH
} EventImportance;

typedef struct {
    uint32_t high_enter_percent;
    uint32_t high_exit_percent;
    uint32_t critical_enter_percent;
    uint32_t critical_exit_percent;
} LoadThresholds;

typedef struct {
    LoadState state;
    LoadThresholds sensor_queue_thresholds;
    LoadThresholds event_queue_thresholds;
} LoadController;

typedef struct {
    bool initialized;
    MotorState last_logged_state;
    uint32_t normal_log_interval;
    uint32_t normal_readings_since_log;
} ProcessingLogPolicy;

bool load_thresholds_are_valid(const LoadThresholds *thresholds);
bool load_controller_init(
    LoadController *controller,
    const LoadThresholds *sensor_queue_thresholds,
    const LoadThresholds *event_queue_thresholds
);
bool load_controller_update(
    LoadController *controller,
    uint32_t sensor_queue_percent,
    uint32_t event_queue_percent,
    LoadState *previous_state
);
const char *load_state_name(LoadState state);

EventImportance event_importance_classify(
    EventSeverity severity,
    EventType event_type,
    TaskId source_task
);
bool load_policy_should_suppress(
    LoadState load_state,
    EventImportance importance,
    uint64_t low_importance_sequence,
    uint32_t high_sample_interval,
    uint32_t critical_sample_interval
);

void processing_log_policy_init(
    ProcessingLogPolicy *policy,
    uint32_t normal_log_interval
);
bool processing_log_policy_should_emit(
    ProcessingLogPolicy *policy,
    MotorState current_state
);

#endif
