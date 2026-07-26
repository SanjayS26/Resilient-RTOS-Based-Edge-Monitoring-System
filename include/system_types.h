#ifndef SYSTEM_TYPES_H
#define SYSTEM_TYPES_H

#include <stdbool.h>
#include <stdint.h>

enum {
    SYSTEM_EVENT_MESSAGE_LENGTH = 512,
    SYSTEM_MODE_REASON_LENGTH = 160
};

typedef enum {
    SCENARIO_NORMAL = 0,
    SCENARIO_OVERHEATING,
    SCENARIO_OVERLOAD
} SimulationScenario;

typedef enum {
    MOTOR_STATE_NORMAL = 0,
    MOTOR_STATE_WARNING,
    MOTOR_STATE_CRITICAL,
    MOTOR_STATE_SENSOR_FAULT
} MotorState;

typedef enum {
    EVENT_SEVERITY_INFO = 0,
    EVENT_SEVERITY_WARNING,
    EVENT_SEVERITY_CRITICAL,
    EVENT_SEVERITY_ERROR,
    EVENT_SEVERITY_COUNT
} EventSeverity;

typedef enum {
    EVENT_TYPE_SENSOR_READING = 0,
    EVENT_TYPE_MOTOR_STATE,
    EVENT_TYPE_WATCHDOG_FAILURE,
    EVENT_TYPE_SAFE_MODE,
    EVENT_TYPE_SYSTEM_STATUS,
    EVENT_TYPE_SYSTEM_ERROR,
    EVENT_TYPE_LOAD_STATE,
    EVENT_TYPE_METRICS_REPORT,
    EVENT_TYPE_FINAL_SUMMARY,
    EVENT_TYPE_QUEUE_WARNING,
    EVENT_TYPE_COUNT
} EventType;

typedef enum {
    TASK_ID_INVALID = 0,
    SENSOR_TASK,
    PROCESSING_TASK,
    LOGGING_TASK,
    WATCHDOG_TASK,
    METRICS_TASK,
    SYSTEM_TASK,
    TASK_ID_COUNT
} TaskId;

typedef enum {
    SYSTEM_MODE_NORMAL = 0,
    SYSTEM_MODE_SAFE
} SystemMode;

typedef enum {
    SENSOR_VALID_NONE = 0U,
    SENSOR_VALID_TEMPERATURE = 1U << 0,
    SENSOR_VALID_VIBRATION = 1U << 1,
    SENSOR_VALID_VOLTAGE = 1U << 2,
    SENSOR_VALID_ALL = SENSOR_VALID_TEMPERATURE |
                       SENSOR_VALID_VIBRATION |
                       SENSOR_VALID_VOLTAGE
} SensorValidityFlag;

typedef struct {
    float temperature_c;
    float vibration_mm_s;
    float voltage_v;
    uint64_t timestamp_ms;
    uint32_t sequence_number;
    uint32_t validity_flags;
} SensorReading;

typedef struct {
    float temperature_warning_c;
    float temperature_critical_c;
    float vibration_warning_mm_s;
    float vibration_critical_mm_s;
    float voltage_critical_low_v;
    float voltage_warning_low_v;
    float voltage_warning_high_v;
    float voltage_critical_high_v;
} MotorThresholds;

typedef struct {
    float temperature_min_c;
    float temperature_max_c;
    float vibration_min_mm_s;
    float vibration_max_mm_s;
    float voltage_min_v;
    float voltage_max_v;
} SensorValidationLimits;

typedef enum {
    HEALTH_CAUSE_NONE = 0U,
    HEALTH_CAUSE_TEMPERATURE_WARNING = 1U << 0,
    HEALTH_CAUSE_TEMPERATURE_CRITICAL = 1U << 1,
    HEALTH_CAUSE_VIBRATION_WARNING = 1U << 2,
    HEALTH_CAUSE_VIBRATION_CRITICAL = 1U << 3,
    HEALTH_CAUSE_VOLTAGE_WARNING = 1U << 4,
    HEALTH_CAUSE_VOLTAGE_CRITICAL = 1U << 5,
    HEALTH_CAUSE_INVALID_TEMPERATURE = 1U << 6,
    HEALTH_CAUSE_INVALID_VIBRATION = 1U << 7,
    HEALTH_CAUSE_INVALID_VOLTAGE = 1U << 8
} HealthCauseFlag;

typedef struct {
    MotorState state;
    uint32_t cause_flags;
} HealthAssessment;

typedef struct {
    uint64_t timestamp_ms;
    EventSeverity severity;
    EventType event_type;
    TaskId source_task;
    char message[SYSTEM_EVENT_MESSAGE_LENGTH];
} SystemEvent;

typedef struct {
    TaskId task_id;
    uint64_t last_heartbeat_ms;
    uint32_t heartbeat_count;
    bool healthy;
} TaskHeartbeat;

typedef struct {
    SystemMode mode;
    TaskId reason_source;
    char reason[SYSTEM_MODE_REASON_LENGTH];
} SystemState;

#endif
