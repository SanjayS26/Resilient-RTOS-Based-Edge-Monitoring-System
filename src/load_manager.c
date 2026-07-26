#include "load_manager.h"

#include <stddef.h>

bool load_thresholds_are_valid(const LoadThresholds *thresholds)
{
    if (thresholds == NULL) {
        return false;
    }

    return (thresholds->high_exit_percent <
            thresholds->high_enter_percent) &&
           (thresholds->high_enter_percent <
            thresholds->critical_enter_percent) &&
           (thresholds->high_exit_percent <
            thresholds->critical_exit_percent) &&
           (thresholds->high_enter_percent <
            thresholds->critical_exit_percent) &&
           (thresholds->critical_exit_percent <
            thresholds->critical_enter_percent) &&
           (thresholds->critical_enter_percent <= 100U);
}

bool load_controller_init(
    LoadController *controller,
    const LoadThresholds *sensor_queue_thresholds,
    const LoadThresholds *event_queue_thresholds
)
{
    if ((controller == NULL) ||
        !load_thresholds_are_valid(sensor_queue_thresholds) ||
        !load_thresholds_are_valid(event_queue_thresholds)) {
        return false;
    }

    controller->state = LOAD_STATE_NORMAL;
    controller->sensor_queue_thresholds =
        *sensor_queue_thresholds;
    controller->event_queue_thresholds =
        *event_queue_thresholds;
    return true;
}

bool load_controller_update(
    LoadController *controller,
    uint32_t sensor_queue_percent,
    uint32_t event_queue_percent,
    LoadState *previous_state
)
{
    bool high_entered;
    bool high_exited;
    bool critical_entered;
    bool critical_exited;

    if ((controller == NULL) || (previous_state == NULL)) {
        return false;
    }

    high_entered =
        (sensor_queue_percent >=
         controller->sensor_queue_thresholds.high_enter_percent) ||
        (event_queue_percent >=
         controller->event_queue_thresholds.high_enter_percent);
    high_exited =
        (sensor_queue_percent <
         controller->sensor_queue_thresholds.high_exit_percent) &&
        (event_queue_percent <
         controller->event_queue_thresholds.high_exit_percent);
    critical_entered =
        (sensor_queue_percent >=
         controller->sensor_queue_thresholds.critical_enter_percent) ||
        (event_queue_percent >=
         controller->event_queue_thresholds.critical_enter_percent);
    critical_exited =
        (sensor_queue_percent <
         controller->sensor_queue_thresholds.critical_exit_percent) &&
        (event_queue_percent <
         controller->event_queue_thresholds.critical_exit_percent);
    *previous_state = controller->state;

    switch (controller->state) {
        case LOAD_STATE_NORMAL:
            if (critical_entered) {
                controller->state = LOAD_STATE_CRITICAL;
            } else if (high_entered) {
                controller->state = LOAD_STATE_HIGH;
            }
            break;

        case LOAD_STATE_HIGH:
            if (critical_entered) {
                controller->state = LOAD_STATE_CRITICAL;
            } else if (high_exited) {
                controller->state = LOAD_STATE_NORMAL;
            }
            break;

        case LOAD_STATE_CRITICAL:
            if (critical_exited) {
                controller->state = high_entered
                    ? LOAD_STATE_HIGH
                    : LOAD_STATE_NORMAL;
            }
            break;

        default:
            controller->state = LOAD_STATE_NORMAL;
            break;
    }

    return controller->state != *previous_state;
}

const char *load_state_name(LoadState state)
{
    switch (state) {
        case LOAD_STATE_NORMAL:
            return "NORMAL";
        case LOAD_STATE_HIGH:
            return "HIGH";
        case LOAD_STATE_CRITICAL:
            return "CRITICAL";
        default:
            return "UNKNOWN";
    }
}

EventImportance event_importance_classify(
    EventSeverity severity,
    EventType event_type,
    TaskId source_task
)
{
    if ((severity == EVENT_SEVERITY_CRITICAL) ||
        (severity == EVENT_SEVERITY_ERROR) ||
        (event_type == EVENT_TYPE_WATCHDOG_FAILURE) ||
        (event_type == EVENT_TYPE_SAFE_MODE)) {
        return EVENT_IMPORTANCE_HIGH;
    }

    if ((severity == EVENT_SEVERITY_WARNING) ||
        (event_type == EVENT_TYPE_LOAD_STATE) ||
        (event_type == EVENT_TYPE_QUEUE_WARNING) ||
        (event_type == EVENT_TYPE_METRICS_REPORT) ||
        (event_type == EVENT_TYPE_FINAL_SUMMARY)) {
        return EVENT_IMPORTANCE_MEDIUM;
    }

    if (((source_task == SENSOR_TASK) &&
         (event_type == EVENT_TYPE_SENSOR_READING)) ||
        ((source_task == PROCESSING_TASK) &&
         (event_type == EVENT_TYPE_MOTOR_STATE))) {
        return EVENT_IMPORTANCE_LOW;
    }

    return EVENT_IMPORTANCE_MEDIUM;
}

bool load_policy_should_suppress(
    LoadState load_state,
    EventImportance importance,
    uint64_t low_importance_sequence,
    uint32_t high_sample_interval,
    uint32_t critical_sample_interval
)
{
    uint32_t interval;

    if ((importance != EVENT_IMPORTANCE_LOW) ||
        (load_state == LOAD_STATE_NORMAL)) {
        return false;
    }
    if (low_importance_sequence == 0U) {
        return false;
    }

    interval = (load_state == LOAD_STATE_CRITICAL)
        ? critical_sample_interval
        : high_sample_interval;
    if (interval <= 1U) {
        return false;
    }

    return ((low_importance_sequence - 1U) % (uint64_t)interval) != 0U;
}

void processing_log_policy_init(
    ProcessingLogPolicy *policy,
    uint32_t normal_log_interval
)
{
    if (policy == NULL) {
        return;
    }

    *policy = (ProcessingLogPolicy) {
        .initialized = false,
        .last_logged_state = MOTOR_STATE_NORMAL,
        .normal_log_interval =
            (normal_log_interval == 0U) ? 1U : normal_log_interval,
        .normal_readings_since_log = 0U
    };
}

bool processing_log_policy_should_emit(
    ProcessingLogPolicy *policy,
    MotorState current_state
)
{
    if (policy == NULL) {
        return false;
    }

    if (!policy->initialized) {
        policy->initialized = true;
        policy->last_logged_state = current_state;
        policy->normal_readings_since_log = 0U;
        return true;
    }

    if (current_state != policy->last_logged_state) {
        policy->last_logged_state = current_state;
        policy->normal_readings_since_log = 0U;
        return true;
    }

    if (current_state != MOTOR_STATE_NORMAL) {
        return true;
    }

    if (policy->normal_readings_since_log < UINT32_MAX) {
        ++policy->normal_readings_since_log;
    }
    if (policy->normal_readings_since_log >=
        policy->normal_log_interval) {
        policy->normal_readings_since_log = 0U;
        return true;
    }
    return false;
}
