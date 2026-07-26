#include "app_config.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "default_config.h"

static bool parse_u32(
    const char *text,
    uint32_t minimum,
    uint32_t *value
)
{
    char *end = NULL;
    unsigned long parsed = 0UL;

    if ((text == NULL) || (value == NULL) || (text[0] == '\0')) {
        return false;
    }

    errno = 0;
    parsed = strtoul(text, &end, 10);
    if ((errno != 0) || (end == text) || (*end != '\0') ||
        (parsed < (unsigned long)minimum) || (parsed > UINT32_MAX)) {
        return false;
    }

    *value = (uint32_t)parsed;
    return true;
}

static bool parse_scenario(const char *text, SimulationScenario *scenario)
{
    if ((text == NULL) || (scenario == NULL)) {
        return false;
    }

    if (strcmp(text, "normal") == 0) {
        *scenario = SCENARIO_NORMAL;
        return true;
    }

    if (strcmp(text, "overheating") == 0) {
        *scenario = SCENARIO_OVERHEATING;
        return true;
    }
    if (strcmp(text, "overload") == 0) {
        *scenario = SCENARIO_OVERLOAD;
        return true;
    }

    return false;
}

static bool parse_freeze_task(const char *text, TaskId *task_id)
{
    if ((text == NULL) || (task_id == NULL)) {
        return false;
    }

    if (strcmp(text, "sensor") == 0) {
        *task_id = SENSOR_TASK;
        return true;
    }
    if (strcmp(text, "processing") == 0) {
        *task_id = PROCESSING_TASK;
        return true;
    }
    if (strcmp(text, "logging") == 0) {
        *task_id = LOGGING_TASK;
        return true;
    }

    return false;
}

static bool copy_log_path(char *destination, size_t size, const char *source)
{
    int written;

    if ((destination == NULL) || (size == 0U) ||
        (source == NULL) || (source[0] == '\0')) {
        return false;
    }

    written = snprintf(destination, size, "%s", source);
    return (written >= 0) && ((size_t)written < size);
}

void app_config_load_defaults(AppConfig *config)
{
    if (config == NULL) {
        return;
    }

    config->thresholds = (MotorThresholds) {
        .temperature_warning_c = DEFAULT_TEMP_WARNING_C,
        .temperature_critical_c = DEFAULT_TEMP_CRITICAL_C,
        .vibration_warning_mm_s = DEFAULT_VIBRATION_WARNING_MM_S,
        .vibration_critical_mm_s = DEFAULT_VIBRATION_CRITICAL_MM_S,
        .voltage_critical_low_v = DEFAULT_VOLTAGE_CRITICAL_LOW_V,
        .voltage_warning_low_v = DEFAULT_VOLTAGE_WARNING_LOW_V,
        .voltage_warning_high_v = DEFAULT_VOLTAGE_WARNING_HIGH_V,
        .voltage_critical_high_v = DEFAULT_VOLTAGE_CRITICAL_HIGH_V
    };

    config->validation_limits = (SensorValidationLimits) {
        .temperature_min_c = DEFAULT_TEMP_VALID_MIN_C,
        .temperature_max_c = DEFAULT_TEMP_VALID_MAX_C,
        .vibration_min_mm_s = DEFAULT_VIBRATION_VALID_MIN_MM_S,
        .vibration_max_mm_s = DEFAULT_VIBRATION_VALID_MAX_MM_S,
        .voltage_min_v = DEFAULT_VOLTAGE_VALID_MIN_V,
        .voltage_max_v = DEFAULT_VOLTAGE_VALID_MAX_V
    };

    config->scenario = SCENARIO_NORMAL;
    config->sensor_period_ms = DEFAULT_SENSOR_PERIOD_MS;
    config->sensor_queue_length = DEFAULT_SENSOR_QUEUE_LENGTH;
    config->event_queue_length = DEFAULT_EVENT_QUEUE_LENGTH;
    config->task_control_poll_ms = DEFAULT_TASK_CONTROL_POLL_MS;
    config->processing_delay_ms = DEFAULT_PROCESSING_DELAY_MS;
    config->logging_delay_ms = DEFAULT_LOGGING_DELAY_MS;
    config->metrics_report_period_ms =
        DEFAULT_METRICS_REPORT_PERIOD_MS;
    config->task_deadline_tolerance_ms =
        DEFAULT_TASK_DEADLINE_TOLERANCE_MS;
    config->normal_state_log_interval =
        DEFAULT_NORMAL_STATE_LOG_INTERVAL;
    config->run_duration_ms = DEFAULT_RUN_DURATION_MS;
    config->shutdown_grace_period_ms =
        DEFAULT_SHUTDOWN_GRACE_PERIOD_MS;
    config->random_seed = DEFAULT_RANDOM_SEED;
    (void)copy_log_path(
        config->log_file_path,
        sizeof(config->log_file_path),
        DEFAULT_LOG_FILE_PATH
    );
    config->watchdog_check_period_ms = DEFAULT_WATCHDOG_CHECK_PERIOD_MS;
    config->sensor_heartbeat_timeout_ms =
        DEFAULT_SENSOR_HEARTBEAT_TIMEOUT_MS;
    config->processing_heartbeat_timeout_ms =
        DEFAULT_PROCESSING_HEARTBEAT_TIMEOUT_MS;
    config->logging_heartbeat_timeout_ms =
        DEFAULT_LOGGING_HEARTBEAT_TIMEOUT_MS;
    config->safe_mode_stops_sensor = DEFAULT_SAFE_MODE_STOPS_SENSOR;
    config->safe_mode_stops_processing =
        DEFAULT_SAFE_MODE_STOPS_PROCESSING;
    config->freeze_task = TASK_ID_INVALID;
    config->freeze_after_ms = DEFAULT_FREEZE_AFTER_MS;
    config->sensor_queue_load_thresholds = (LoadThresholds) {
        .high_enter_percent = DEFAULT_LOAD_HIGH_ENTER_PERCENT,
        .high_exit_percent = DEFAULT_LOAD_HIGH_EXIT_PERCENT,
        .critical_enter_percent =
            DEFAULT_LOAD_CRITICAL_ENTER_PERCENT,
        .critical_exit_percent =
            DEFAULT_LOAD_CRITICAL_EXIT_PERCENT
    };
    config->event_queue_load_thresholds =
        config->sensor_queue_load_thresholds;
    config->high_load_sample_interval =
        DEFAULT_HIGH_LOAD_SAMPLE_INTERVAL;
    config->critical_load_sample_interval =
        DEFAULT_CRITICAL_LOAD_SAMPLE_INTERVAL;
}

ArgumentParseResult app_config_parse_arguments(
    int argc,
    char *argv[],
    AppConfig *config
)
{
    int index = 1;
    bool sensor_period_overridden = false;
    bool processing_delay_overridden = false;
    bool logging_delay_overridden = false;

    if ((argv == NULL) || (config == NULL)) {
        return ARGUMENTS_INVALID;
    }

    while (index < argc) {
        if (strcmp(argv[index], "--help") == 0) {
            return ARGUMENTS_HELP_REQUESTED;
        }

        if (strcmp(argv[index], "--scenario") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_scenario(argv[index], &config->scenario)) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--seed") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(argv[index], 1U, &config->random_seed)) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--log-file") == 0) {
            ++index;
            if ((index >= argc) ||
                !copy_log_path(
                    config->log_file_path,
                    sizeof(config->log_file_path),
                    argv[index])) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--freeze-task") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_freeze_task(argv[index], &config->freeze_task)) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--freeze-after-ms") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(argv[index], 0U, &config->freeze_after_ms)) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--sensor-period-ms") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(argv[index], 1U, &config->sensor_period_ms)) {
                return ARGUMENTS_INVALID;
            }
            sensor_period_overridden = true;
        } else if (strcmp(argv[index], "--processing-delay-ms") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(argv[index], 0U, &config->processing_delay_ms)) {
                return ARGUMENTS_INVALID;
            }
            processing_delay_overridden = true;
        } else if (strcmp(argv[index], "--logging-delay-ms") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(argv[index], 0U, &config->logging_delay_ms)) {
                return ARGUMENTS_INVALID;
            }
            logging_delay_overridden = true;
        } else if (strcmp(argv[index], "--metrics-period-ms") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(
                    argv[index],
                    1U,
                    &config->metrics_report_period_ms)) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--normal-log-interval") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(
                    argv[index],
                    1U,
                    &config->normal_state_log_interval)) {
                return ARGUMENTS_INVALID;
            }
        } else if (strcmp(argv[index], "--duration-ms") == 0) {
            ++index;
            if ((index >= argc) ||
                !parse_u32(argv[index], 1U, &config->run_duration_ms)) {
                return ARGUMENTS_INVALID;
            }
        } else {
            return ARGUMENTS_INVALID;
        }

        ++index;
    }

    if (config->scenario == SCENARIO_OVERLOAD) {
        if (!sensor_period_overridden) {
            config->sensor_period_ms =
                DEFAULT_OVERLOAD_SENSOR_PERIOD_MS;
        }
        if (!processing_delay_overridden) {
            config->processing_delay_ms =
                DEFAULT_OVERLOAD_PROCESSING_DELAY_MS;
        }
        if (!logging_delay_overridden) {
            config->logging_delay_ms =
                DEFAULT_OVERLOAD_LOGGING_DELAY_MS;
        }
    }

    return ARGUMENTS_OK;
}

void app_config_print_usage(const char *program_name)
{
    const char *name = (program_name != NULL) ? program_name : "edge_monitor";

    printf(
        "Usage: %s [--scenario normal|overheating|overload] "
        "[--seed 1..%lu] [--log-file path] "
        "[--freeze-task sensor|processing|logging] "
        "[--freeze-after-ms milliseconds] "
        "[--sensor-period-ms milliseconds] "
        "[--processing-delay-ms milliseconds] "
        "[--logging-delay-ms milliseconds] "
        "[--metrics-period-ms milliseconds] "
        "[--normal-log-interval count] "
        "[--duration-ms milliseconds] [--help]\n",
        name,
        (unsigned long)UINT32_MAX
    );
}

const char *simulation_scenario_name(SimulationScenario scenario)
{
    switch (scenario) {
        case SCENARIO_NORMAL:
            return "NORMAL";
        case SCENARIO_OVERHEATING:
            return "OVERHEATING";
        case SCENARIO_OVERLOAD:
            return "OVERLOAD";
        default:
            return "UNKNOWN";
    }
}
