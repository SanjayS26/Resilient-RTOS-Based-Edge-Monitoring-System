#ifndef HEALTH_MONITOR_H
#define HEALTH_MONITOR_H

#include "system_types.h"

HealthAssessment health_monitor_assess(
    const SensorReading *reading,
    const MotorThresholds *thresholds,
    const SensorValidationLimits *limits
);

const char *motor_state_name(MotorState state);

#endif

