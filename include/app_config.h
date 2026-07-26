#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <stdint.h>

#include "load_manager.h"
#include "system_types.h"

enum {
    APP_LOG_FILE_PATH_LENGTH = 256
};

typedef struct {
    MotorThresholds thresholds;
    SensorValidationLimits validation_limits;
    SimulationScenario scenario;
    uint32_t sensor_period_ms;
    uint32_t sensor_queue_length;
    uint32_t event_queue_length;
    uint32_t task_control_poll_ms;
    uint32_t processing_delay_ms;
    uint32_t logging_delay_ms;
    uint32_t metrics_report_period_ms;
    uint32_t task_deadline_tolerance_ms;
    uint32_t normal_state_log_interval;
    uint32_t run_duration_ms;
    uint32_t shutdown_grace_period_ms;
    uint32_t random_seed;
    char log_file_path[APP_LOG_FILE_PATH_LENGTH];
    uint32_t watchdog_check_period_ms;
    uint32_t sensor_heartbeat_timeout_ms;
    uint32_t processing_heartbeat_timeout_ms;
    uint32_t logging_heartbeat_timeout_ms;
    bool safe_mode_stops_sensor;
    bool safe_mode_stops_processing;
    TaskId freeze_task;
    uint32_t freeze_after_ms;
    LoadThresholds sensor_queue_load_thresholds;
    LoadThresholds event_queue_load_thresholds;
    uint32_t high_load_sample_interval;
    uint32_t critical_load_sample_interval;
} AppConfig;

typedef enum {
    ARGUMENTS_OK = 0,
    ARGUMENTS_HELP_REQUESTED,
    ARGUMENTS_INVALID
} ArgumentParseResult;

void app_config_load_defaults(AppConfig *config);
ArgumentParseResult app_config_parse_arguments(
    int argc,
    char *argv[],
    AppConfig *config
);
void app_config_print_usage(const char *program_name);
const char *simulation_scenario_name(SimulationScenario scenario);

#endif
