#include "health_monitor.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

static bool value_is_valid(float value, float minimum, float maximum)
{
    return isfinite(value) && (value >= minimum) && (value <= maximum);
}

static uint32_t validate_reading(
    const SensorReading *reading,
    const SensorValidationLimits *limits
)
{
    uint32_t causes = HEALTH_CAUSE_NONE;

    if (((reading->validity_flags & SENSOR_VALID_TEMPERATURE) == 0U) ||
        !value_is_valid(
            reading->temperature_c,
            limits->temperature_min_c,
            limits->temperature_max_c
        )) {
        causes |= HEALTH_CAUSE_INVALID_TEMPERATURE;
    }

    if (((reading->validity_flags & SENSOR_VALID_VIBRATION) == 0U) ||
        !value_is_valid(
            reading->vibration_mm_s,
            limits->vibration_min_mm_s,
            limits->vibration_max_mm_s
        )) {
        causes |= HEALTH_CAUSE_INVALID_VIBRATION;
    }

    if (((reading->validity_flags & SENSOR_VALID_VOLTAGE) == 0U) ||
        !value_is_valid(
            reading->voltage_v,
            limits->voltage_min_v,
            limits->voltage_max_v
        )) {
        causes |= HEALTH_CAUSE_INVALID_VOLTAGE;
    }

    return causes;
}

HealthAssessment health_monitor_assess(
    const SensorReading *reading,
    const MotorThresholds *thresholds,
    const SensorValidationLimits *limits
)
{
    HealthAssessment assessment = {
        .state = MOTOR_STATE_SENSOR_FAULT,
        .cause_flags = HEALTH_CAUSE_INVALID_TEMPERATURE |
                       HEALTH_CAUSE_INVALID_VIBRATION |
                       HEALTH_CAUSE_INVALID_VOLTAGE
    };

    if ((reading == NULL) || (thresholds == NULL) || (limits == NULL)) {
        return assessment;
    }

    assessment.cause_flags = validate_reading(reading, limits);
    if (assessment.cause_flags != HEALTH_CAUSE_NONE) {
        return assessment;
    }

    assessment.state = MOTOR_STATE_NORMAL;

    if (reading->temperature_c >= thresholds->temperature_critical_c) {
        assessment.cause_flags |= HEALTH_CAUSE_TEMPERATURE_CRITICAL;
        assessment.state = MOTOR_STATE_CRITICAL;
    } else if (reading->temperature_c >= thresholds->temperature_warning_c) {
        assessment.cause_flags |= HEALTH_CAUSE_TEMPERATURE_WARNING;
        assessment.state = MOTOR_STATE_WARNING;
    }

    if (reading->vibration_mm_s >= thresholds->vibration_critical_mm_s) {
        assessment.cause_flags |= HEALTH_CAUSE_VIBRATION_CRITICAL;
        assessment.state = MOTOR_STATE_CRITICAL;
    } else if (reading->vibration_mm_s >= thresholds->vibration_warning_mm_s) {
        assessment.cause_flags |= HEALTH_CAUSE_VIBRATION_WARNING;
        if (assessment.state == MOTOR_STATE_NORMAL) {
            assessment.state = MOTOR_STATE_WARNING;
        }
    }

    if ((reading->voltage_v < thresholds->voltage_critical_low_v) ||
        (reading->voltage_v > thresholds->voltage_critical_high_v)) {
        assessment.cause_flags |= HEALTH_CAUSE_VOLTAGE_CRITICAL;
        assessment.state = MOTOR_STATE_CRITICAL;
    } else if ((reading->voltage_v < thresholds->voltage_warning_low_v) ||
               (reading->voltage_v > thresholds->voltage_warning_high_v)) {
        assessment.cause_flags |= HEALTH_CAUSE_VOLTAGE_WARNING;
        if (assessment.state == MOTOR_STATE_NORMAL) {
            assessment.state = MOTOR_STATE_WARNING;
        }
    }

    return assessment;
}

const char *motor_state_name(MotorState state)
{
    switch (state) {
        case MOTOR_STATE_NORMAL:
            return "NORMAL";
        case MOTOR_STATE_WARNING:
            return "WARNING";
        case MOTOR_STATE_CRITICAL:
            return "CRITICAL";
        case MOTOR_STATE_SENSOR_FAULT:
            return "SENSOR_FAULT";
        default:
            return "UNKNOWN";
    }
}
