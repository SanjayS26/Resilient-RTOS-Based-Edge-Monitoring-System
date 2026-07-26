#include <math.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>

#include "unity.h"

#include "app_config.h"
#include "event_logger.h"
#include "heartbeat_monitor.h"
#include "health_monitor.h"
#include "load_manager.h"
#include "metrics_report.h"
#include "queue_metrics.h"
#include "runtime_metrics.h"
#include "sensor_simulator.h"
#include "system_state.h"

static AppConfig test_config;

static SensorReading valid_reading(
    float temperature_c,
    float vibration_mm_s,
    float voltage_v
)
{
    return (SensorReading) {
        .temperature_c = temperature_c,
        .vibration_mm_s = vibration_mm_s,
        .voltage_v = voltage_v,
        .timestamp_ms = 1000U,
        .sequence_number = 1U,
        .validity_flags = SENSOR_VALID_ALL
    };
}

void setUp(void)
{
    app_config_load_defaults(&test_config);
}

void tearDown(void)
{
}

static void test_normal_reading_is_normal(void)
{
    const SensorReading reading = valid_reading(55.0F, 2.0F, 230.0F);
    const HealthAssessment result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_NORMAL, result.state);
    TEST_ASSERT_EQUAL_UINT32(HEALTH_CAUSE_NONE, result.cause_flags);
}

static void test_warning_boundary_is_warning(void)
{
    const SensorReading reading = valid_reading(70.0F, 4.0F, 209.0F);
    const HealthAssessment result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_WARNING, result.state);
    TEST_ASSERT_BITS_HIGH(
        HEALTH_CAUSE_TEMPERATURE_WARNING,
        result.cause_flags
    );
    TEST_ASSERT_BITS_HIGH(HEALTH_CAUSE_VIBRATION_WARNING, result.cause_flags);
    TEST_ASSERT_BITS_HIGH(HEALTH_CAUSE_VOLTAGE_WARNING, result.cause_flags);
}

static void test_any_critical_condition_makes_state_critical(void)
{
    const SensorReading reading = valid_reading(90.0F, 2.0F, 230.0F);
    const HealthAssessment result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_CRITICAL, result.state);
    TEST_ASSERT_BITS_HIGH(
        HEALTH_CAUSE_TEMPERATURE_CRITICAL,
        result.cause_flags
    );
}

static void test_missing_or_nonfinite_value_is_sensor_fault(void)
{
    SensorReading reading = valid_reading(NAN, 2.0F, 230.0F);
    HealthAssessment result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_SENSOR_FAULT, result.state);
    TEST_ASSERT_BITS_HIGH(
        HEALTH_CAUSE_INVALID_TEMPERATURE,
        result.cause_flags
    );

    reading = valid_reading(45.0F, 2.0F, 230.0F);
    reading.validity_flags &= ~((uint32_t)SENSOR_VALID_VOLTAGE);
    result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_SENSOR_FAULT, result.state);
    TEST_ASSERT_BITS_HIGH(HEALTH_CAUSE_INVALID_VOLTAGE, result.cause_flags);
}

static void test_voltage_warning_and_critical_ranges(void)
{
    SensorReading reading = valid_reading(45.0F, 2.0F, 205.0F);
    HealthAssessment result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_WARNING, result.state);

    reading.voltage_v = 189.9F;
    result = health_monitor_assess(
        &reading,
        &test_config.thresholds,
        &test_config.validation_limits
    );

    TEST_ASSERT_EQUAL_INT(MOTOR_STATE_CRITICAL, result.state);
    TEST_ASSERT_BITS_HIGH(HEALTH_CAUSE_VOLTAGE_CRITICAL, result.cause_flags);
}

static void test_overheating_scenario_rises_gradually(void)
{
    SensorSimulator simulator;
    SensorReading first;
    SensorReading tenth;
    int index;

    TEST_ASSERT_TRUE(sensor_simulator_init(
        &simulator,
        SCENARIO_OVERHEATING,
        12345U
    ));
    TEST_ASSERT_TRUE(sensor_simulator_next(&simulator, 0U, &first));

    tenth = first;
    for (index = 1; index < 10; ++index) {
        TEST_ASSERT_TRUE(sensor_simulator_next(
            &simulator,
            (uint64_t)index * 500U,
            &tenth
        ));
    }

    TEST_ASSERT_GREATER_THAN_FLOAT(
        first.temperature_c + 20.0F,
        tenth.temperature_c
    );
    TEST_ASSERT_EQUAL_UINT32(10U, tenth.sequence_number);
}

static void test_normal_scenario_remains_in_safe_ranges(void)
{
    SensorSimulator simulator;
    SensorReading reading;
    int index;

    TEST_ASSERT_TRUE(sensor_simulator_init(
        &simulator,
        SCENARIO_NORMAL,
        12345U
    ));

    for (index = 0; index < 100; ++index) {
        TEST_ASSERT_TRUE(sensor_simulator_next(
            &simulator,
            (uint64_t)index * 500U,
            &reading
        ));
        TEST_ASSERT_LESS_THAN_FLOAT(
            test_config.thresholds.temperature_warning_c,
            reading.temperature_c
        );
        TEST_ASSERT_LESS_THAN_FLOAT(
            test_config.thresholds.vibration_warning_mm_s,
            reading.vibration_mm_s
        );
        TEST_ASSERT_GREATER_OR_EQUAL_FLOAT(
            test_config.thresholds.voltage_warning_low_v,
            reading.voltage_v
        );
        TEST_ASSERT_LESS_OR_EQUAL_FLOAT(
            test_config.thresholds.voltage_warning_high_v,
            reading.voltage_v
        );
    }
}

static void test_same_seed_produces_same_reading(void)
{
    SensorSimulator first_simulator;
    SensorSimulator second_simulator;
    SensorReading first;
    SensorReading second;

    TEST_ASSERT_TRUE(sensor_simulator_init(
        &first_simulator,
        SCENARIO_NORMAL,
        42U
    ));
    TEST_ASSERT_TRUE(sensor_simulator_init(
        &second_simulator,
        SCENARIO_NORMAL,
        42U
    ));
    TEST_ASSERT_TRUE(sensor_simulator_next(&first_simulator, 0U, &first));
    TEST_ASSERT_TRUE(sensor_simulator_next(&second_simulator, 0U, &second));

    TEST_ASSERT_EQUAL_FLOAT(first.temperature_c, second.temperature_c);
    TEST_ASSERT_EQUAL_FLOAT(first.vibration_mm_s, second.vibration_mm_s);
    TEST_ASSERT_EQUAL_FLOAT(first.voltage_v, second.voltage_v);
}

static void test_heartbeat_is_initially_healthy(void)
{
    HeartbeatTable table;
    TaskHeartbeat heartbeat;

    heartbeat_table_init(&table, 100U);

    TEST_ASSERT_TRUE(heartbeat_table_get(
        &table,
        SENSOR_TASK,
        &heartbeat
    ));
    TEST_ASSERT_TRUE(heartbeat.healthy);
    TEST_ASSERT_EQUAL_UINT32(0U, heartbeat.heartbeat_count);
    TEST_ASSERT_EQUAL_UINT64(100U, heartbeat.last_heartbeat_ms);
}

static void test_heartbeat_becomes_stale_at_timeout(void)
{
    const TaskHeartbeat heartbeat = {
        .task_id = PROCESSING_TASK,
        .last_heartbeat_ms = 1000U,
        .heartbeat_count = 1U,
        .healthy = true
    };

    TEST_ASSERT_TRUE(heartbeat_is_stale(&heartbeat, 2500U, 1500U));
}

static void test_heartbeat_remains_healthy_inside_timeout(void)
{
    const TaskHeartbeat heartbeat = {
        .task_id = LOGGING_TASK,
        .last_heartbeat_ms = 1000U,
        .heartbeat_count = 1U,
        .healthy = true
    };

    TEST_ASSERT_FALSE(heartbeat_is_stale(&heartbeat, 2499U, 1500U));
}

static void test_safe_mode_transitions_from_normal_to_safe(void)
{
    SystemState state;

    system_state_init(&state);
    TEST_ASSERT_FALSE(system_state_is_safe(&state));

    TEST_ASSERT_TRUE(system_state_enter_safe(
        &state,
        SENSOR_TASK,
        "sensor heartbeat timeout"
    ));
    TEST_ASSERT_TRUE(system_state_is_safe(&state));
}

static void test_safe_mode_cannot_be_entered_repeatedly(void)
{
    SystemState state;

    system_state_init(&state);
    TEST_ASSERT_TRUE(system_state_enter_safe(
        &state,
        SENSOR_TASK,
        "first reason"
    ));
    TEST_ASSERT_FALSE(system_state_enter_safe(
        &state,
        PROCESSING_TASK,
        "second reason"
    ));
}

static void test_safe_mode_reason_is_preserved(void)
{
    SystemState state;

    system_state_init(&state);
    TEST_ASSERT_TRUE(system_state_enter_safe(
        &state,
        PROCESSING_TASK,
        "processing heartbeat timeout"
    ));

    TEST_ASSERT_EQUAL_INT(PROCESSING_TASK, state.reason_source);
    TEST_ASSERT_EQUAL_STRING(
        "processing heartbeat timeout",
        state.reason
    );
}

static void test_event_format_contains_expected_fields(void)
{
    SystemEvent event;
    char formatted[320];

    TEST_ASSERT_TRUE(system_event_init(
        &event,
        5000U,
        EVENT_SEVERITY_WARNING,
        EVENT_TYPE_MOTOR_STATE,
        PROCESSING_TASK,
        "motor_state=WARNING high_temperature=70.1C"
    ));
    TEST_ASSERT_TRUE(system_event_format(
        &event,
        formatted,
        sizeof(formatted)
    ));

    TEST_ASSERT_EQUAL_STRING(
        "[00005000 ms] [PROCESSING] [WARNING] "
        "motor_state=WARNING high_temperature=70.1C",
        formatted
    );
}

static void test_invalid_task_identifiers_are_safe(void)
{
    HeartbeatTable table;
    SystemState state;
    SystemEvent event;
    char formatted[256];
    const TaskId invalid_task = (TaskId)999;

    heartbeat_table_init(&table, 0U);
    system_state_init(&state);

    TEST_ASSERT_FALSE(task_id_is_valid(invalid_task));
    TEST_ASSERT_EQUAL_STRING("UNKNOWN", task_id_name(invalid_task));
    TEST_ASSERT_FALSE(heartbeat_table_update(
        &table,
        invalid_task,
        100U
    ));
    TEST_ASSERT_FALSE(system_state_enter_safe(
        &state,
        invalid_task,
        "invalid source"
    ));

    TEST_ASSERT_TRUE(system_event_init(
        &event,
        100U,
        EVENT_SEVERITY_ERROR,
        EVENT_TYPE_SYSTEM_ERROR,
        invalid_task,
        "invalid_source"
    ));
    TEST_ASSERT_TRUE(system_event_format(
        &event,
        formatted,
        sizeof(formatted)
    ));
    TEST_ASSERT_NOT_NULL(strstr(formatted, "[UNKNOWN]"));
}

static LoadThresholds test_load_thresholds(void)
{
    return (LoadThresholds) {
        .high_enter_percent = 70U,
        .high_exit_percent = 60U,
        .critical_enter_percent = 90U,
        .critical_exit_percent = 80U
    };
}

static void test_runtime_metric_initialization(void)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, SENSOR_TASK, 500U);

    TEST_ASSERT_EQUAL_INT(SENSOR_TASK, metric.task_id);
    TEST_ASSERT_EQUAL_UINT64(500U, metric.expected_period_ms);
    TEST_ASSERT_EQUAL_UINT64(0U, metric.execution_count);
    TEST_ASSERT_EQUAL_UINT64(0U, metric.deadline_miss_count);
}

static void test_runtime_execution_count_updates(void)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, PROCESSING_TASK, 100U);
    TEST_ASSERT_TRUE(runtime_metric_record_start(
        &metric,
        100U,
        105U,
        10U
    ));
    TEST_ASSERT_TRUE(runtime_metric_record_finish(&metric, 125U));

    TEST_ASSERT_EQUAL_UINT64(1U, metric.execution_count);
    TEST_ASSERT_EQUAL_UINT64(20U, metric.last_execution_time_ms);
    TEST_ASSERT_EQUAL_UINT64(20U, metric.total_execution_time_ms);
}

static void test_runtime_maximum_execution_time_updates(void)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, LOGGING_TASK, 100U);
    TEST_ASSERT_TRUE(runtime_metric_record_start(
        &metric, 0U, 0U, 5U
    ));
    TEST_ASSERT_TRUE(runtime_metric_record_finish(&metric, 8U));
    TEST_ASSERT_TRUE(runtime_metric_record_start(
        &metric, 100U, 100U, 5U
    ));
    TEST_ASSERT_TRUE(runtime_metric_record_finish(&metric, 125U));

    TEST_ASSERT_EQUAL_UINT64(25U, metric.maximum_execution_time_ms);
    TEST_ASSERT_EQUAL_UINT64(8U, metric.minimum_execution_time_ms);
}

static void test_runtime_deadline_miss_and_start_delay(void)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, WATCHDOG_TASK, 250U);
    TEST_ASSERT_TRUE(runtime_metric_record_start(
        &metric,
        1000U,
        1011U,
        10U
    ));

    TEST_ASSERT_EQUAL_UINT64(1U, metric.deadline_miss_count);
    TEST_ASSERT_EQUAL_UINT64(11U, metric.maximum_start_delay_ms);
    TEST_ASSERT_EQUAL_UINT64(11U, metric.total_start_delay_ms);
}

static void test_early_task_start_has_zero_delay(void)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, SENSOR_TASK, 500U);
    TEST_ASSERT_TRUE(runtime_metric_record_start(
        &metric,
        500U,
        499U,
        0U
    ));

    TEST_ASSERT_EQUAL_UINT64(0U, metric.maximum_start_delay_ms);
    TEST_ASSERT_EQUAL_UINT64(0U, metric.deadline_miss_count);
}

static void test_deadline_tolerance_boundary_is_not_a_miss(void)
{
    TaskRuntimeMetric metric;

    runtime_metric_init(&metric, SENSOR_TASK, 500U);
    TEST_ASSERT_TRUE(runtime_metric_record_start(
        &metric,
        500U,
        510U,
        10U
    ));

    TEST_ASSERT_EQUAL_UINT64(10U, metric.maximum_start_delay_ms);
    TEST_ASSERT_EQUAL_UINT64(0U, metric.deadline_miss_count);
}

static void test_queue_high_water_mark_updates(void)
{
    QueueMetrics metrics;

    queue_metrics_init(&metrics, QUEUE_ID_SENSOR_DATA, 10U);
    queue_metrics_observe_depth(&metrics, 7U);
    queue_metrics_observe_depth(&metrics, 3U);

    TEST_ASSERT_EQUAL_UINT32(3U, metrics.current_depth);
    TEST_ASSERT_EQUAL_UINT32(7U, metrics.maximum_observed_depth);
}

static void test_queue_send_failure_is_counted(void)
{
    QueueMetrics metrics;

    queue_metrics_init(&metrics, QUEUE_ID_EVENT_LOGGING, 8U);
    queue_metrics_record_send(&metrics, false, 8U);

    TEST_ASSERT_EQUAL_UINT64(1U, metrics.failed_send_count);
    TEST_ASSERT_EQUAL_UINT64(1U, metrics.dropped_item_count);
    TEST_ASSERT_EQUAL_UINT64(1U, metrics.queue_full_occurrence_count);
}

static void test_queue_successful_operations_are_counted(void)
{
    QueueMetrics metrics;

    queue_metrics_init(&metrics, QUEUE_ID_SENSOR_DATA, 8U);
    queue_metrics_record_send(&metrics, true, 1U);
    queue_metrics_record_receive(&metrics, true, 0U);

    TEST_ASSERT_EQUAL_UINT64(1U, metrics.successful_send_count);
    TEST_ASSERT_EQUAL_UINT64(1U, metrics.successful_receive_count);
    TEST_ASSERT_EQUAL_UINT32(1U, metrics.maximum_observed_depth);
    TEST_ASSERT_EQUAL_UINT32(0U, metrics.current_depth);
}

static void test_queue_warning_aggregates_drops_for_one_second(void)
{
    QueueWarningAggregator aggregator;
    uint64_t drops_since_warning = 0U;
    uint64_t timestamp_ms;

    queue_warning_aggregator_init(&aggregator, 0U);

    for (timestamp_ms = 20U;
         timestamp_ms < 1000U;
         timestamp_ms += 20U) {
        TEST_ASSERT_FALSE(queue_warning_aggregator_record_drop(
            &aggregator,
            timestamp_ms,
            1000U,
            &drops_since_warning
        ));
    }

    TEST_ASSERT_TRUE(queue_warning_aggregator_record_drop(
        &aggregator,
        1000U,
        1000U,
        &drops_since_warning
    ));
    TEST_ASSERT_EQUAL_UINT64(50U, drops_since_warning);

    TEST_ASSERT_FALSE(queue_warning_aggregator_record_drop(
        &aggregator,
        1020U,
        1000U,
        &drops_since_warning
    ));
    TEST_ASSERT_TRUE(queue_warning_aggregator_record_drop(
        &aggregator,
        2000U,
        1000U,
        &drops_since_warning
    ));
    TEST_ASSERT_EQUAL_UINT64(2U, drops_since_warning);
}

static void test_saturating_counter_does_not_wrap(void)
{
    TEST_ASSERT_EQUAL_UINT64(
        UINT64_MAX,
        saturating_increment_u64(UINT64_MAX)
    );
    TEST_ASSERT_EQUAL_UINT64(
        UINT64_MAX,
        saturating_add_u64(UINT64_MAX - 2U, 10U)
    );
}

static void test_load_state_transitions_to_high_and_critical(void)
{
    const LoadThresholds thresholds = test_load_thresholds();
    LoadController controller;
    LoadState previous;

    TEST_ASSERT_TRUE(load_controller_init(
        &controller,
        &thresholds,
        &thresholds
    ));
    TEST_ASSERT_TRUE(load_controller_update(
        &controller, 70U, 10U, &previous
    ));
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_NORMAL, previous);
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_HIGH, controller.state);

    TEST_ASSERT_TRUE(load_controller_update(
        &controller, 90U, 10U, &previous
    ));
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_CRITICAL, controller.state);
}

static void test_load_hysteresis_prevents_rapid_oscillation(void)
{
    const LoadThresholds thresholds = test_load_thresholds();
    LoadController controller;
    LoadState previous;

    TEST_ASSERT_TRUE(load_controller_init(
        &controller,
        &thresholds,
        &thresholds
    ));
    (void)load_controller_update(&controller, 70U, 0U, &previous);

    TEST_ASSERT_FALSE(load_controller_update(
        &controller, 65U, 0U, &previous
    ));
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_HIGH, controller.state);

    TEST_ASSERT_TRUE(load_controller_update(
        &controller, 59U, 0U, &previous
    ));
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_NORMAL, controller.state);

    (void)load_controller_update(&controller, 95U, 0U, &previous);
    TEST_ASSERT_FALSE(load_controller_update(
        &controller, 85U, 0U, &previous
    ));
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_CRITICAL, controller.state);
}

static void test_queue_load_thresholds_are_independent(void)
{
    LoadThresholds sensor_thresholds = test_load_thresholds();
    LoadThresholds event_thresholds = test_load_thresholds();
    LoadController controller;
    LoadState previous;

    sensor_thresholds.high_enter_percent = 75U;
    event_thresholds.high_enter_percent = 65U;

    TEST_ASSERT_TRUE(load_controller_init(
        &controller,
        &sensor_thresholds,
        &event_thresholds
    ));
    TEST_ASSERT_TRUE(load_controller_update(
        &controller,
        70U,
        65U,
        &previous
    ));
    TEST_ASSERT_EQUAL_INT(LOAD_STATE_HIGH, controller.state);
}

static void test_high_load_suppresses_low_importance_events(void)
{
    TEST_ASSERT_FALSE(load_policy_should_suppress(
        LOAD_STATE_HIGH,
        EVENT_IMPORTANCE_LOW,
        1U,
        5U,
        20U
    ));
    TEST_ASSERT_TRUE(load_policy_should_suppress(
        LOAD_STATE_HIGH,
        EVENT_IMPORTANCE_LOW,
        2U,
        5U,
        20U
    ));
}

static void test_critical_load_suppresses_more_aggressively(void)
{
    TEST_ASSERT_TRUE(load_policy_should_suppress(
        LOAD_STATE_CRITICAL,
        EVENT_IMPORTANCE_LOW,
        2U,
        5U,
        20U
    ));
    TEST_ASSERT_FALSE(load_policy_should_suppress(
        LOAD_STATE_CRITICAL,
        EVENT_IMPORTANCE_LOW,
        21U,
        5U,
        20U
    ));
}

static void test_high_importance_events_are_never_suppressed(void)
{
    TEST_ASSERT_FALSE(load_policy_should_suppress(
        LOAD_STATE_CRITICAL,
        EVENT_IMPORTANCE_HIGH,
        2U,
        5U,
        20U
    ));
}

static void test_processing_state_transitions_are_logged(void)
{
    ProcessingLogPolicy policy;

    processing_log_policy_init(&policy, 10U);

    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_NORMAL
    ));
    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_WARNING
    ));
    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_CRITICAL
    ));
    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_WARNING
    ));
    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_NORMAL
    ));
}

static void test_periodic_normal_state_logging_is_suppressed(void)
{
    ProcessingLogPolicy policy;

    processing_log_policy_init(&policy, 3U);

    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_NORMAL
    ));
    TEST_ASSERT_FALSE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_NORMAL
    ));
    TEST_ASSERT_FALSE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_NORMAL
    ));
    TEST_ASSERT_TRUE(processing_log_policy_should_emit(
        &policy, MOTOR_STATE_NORMAL
    ));
}

static void test_final_summary_calculations_and_format(void)
{
    const LoadThresholds thresholds = test_load_thresholds();
    MonitoringSnapshot snapshot = { 0 };
    SystemState state;
    char summary[2048];

    runtime_metrics_table_init(
        &snapshot.task_metrics,
        500U,
        100U,
        100U,
        250U
    );
    queue_metrics_init(
        &snapshot.sensor_queue,
        QUEUE_ID_SENSOR_DATA,
        8U
    );
    queue_metrics_init(
        &snapshot.event_queue,
        QUEUE_ID_EVENT_LOGGING,
        32U
    );
    TEST_ASSERT_TRUE(load_controller_init(
        &snapshot.load_controller,
        &thresholds,
        &thresholds
    ));
    TEST_ASSERT_TRUE(runtime_metrics_table_record_start(
        &snapshot.task_metrics,
        SENSOR_TASK,
        0U,
        20U,
        10U
    ));
    TEST_ASSERT_TRUE(runtime_metrics_table_record_finish(
        &snapshot.task_metrics,
        SENSOR_TASK,
        25U
    ));
    system_state_init(&state);
    TEST_ASSERT_TRUE(system_state_enter_safe(
        &state,
        SENSOR_TASK,
        "sensor timeout"
    ));

    TEST_ASSERT_EQUAL_UINT64(
        1U,
        metrics_total_execution_count(&snapshot.task_metrics)
    );
    TEST_ASSERT_EQUAL_UINT64(
        1U,
        metrics_total_deadline_misses(&snapshot.task_metrics)
    );
    TEST_ASSERT_TRUE(metrics_format_final_summary(
        15000U,
        &snapshot,
        &state,
        summary,
        sizeof(summary)
    ));
    TEST_ASSERT_NOT_NULL(strstr(summary, "runtime_ms=15000"));
    TEST_ASSERT_NOT_NULL(strstr(summary, "mode=SAFE"));
    TEST_ASSERT_NOT_NULL(strstr(summary, "sensor timeout"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_normal_reading_is_normal);
    RUN_TEST(test_warning_boundary_is_warning);
    RUN_TEST(test_any_critical_condition_makes_state_critical);
    RUN_TEST(test_missing_or_nonfinite_value_is_sensor_fault);
    RUN_TEST(test_voltage_warning_and_critical_ranges);
    RUN_TEST(test_overheating_scenario_rises_gradually);
    RUN_TEST(test_normal_scenario_remains_in_safe_ranges);
    RUN_TEST(test_same_seed_produces_same_reading);
    RUN_TEST(test_heartbeat_is_initially_healthy);
    RUN_TEST(test_heartbeat_becomes_stale_at_timeout);
    RUN_TEST(test_heartbeat_remains_healthy_inside_timeout);
    RUN_TEST(test_safe_mode_transitions_from_normal_to_safe);
    RUN_TEST(test_safe_mode_cannot_be_entered_repeatedly);
    RUN_TEST(test_safe_mode_reason_is_preserved);
    RUN_TEST(test_event_format_contains_expected_fields);
    RUN_TEST(test_invalid_task_identifiers_are_safe);
    RUN_TEST(test_runtime_metric_initialization);
    RUN_TEST(test_runtime_execution_count_updates);
    RUN_TEST(test_runtime_maximum_execution_time_updates);
    RUN_TEST(test_runtime_deadline_miss_and_start_delay);
    RUN_TEST(test_early_task_start_has_zero_delay);
    RUN_TEST(test_deadline_tolerance_boundary_is_not_a_miss);
    RUN_TEST(test_queue_high_water_mark_updates);
    RUN_TEST(test_queue_send_failure_is_counted);
    RUN_TEST(test_queue_successful_operations_are_counted);
    RUN_TEST(test_queue_warning_aggregates_drops_for_one_second);
    RUN_TEST(test_saturating_counter_does_not_wrap);
    RUN_TEST(test_load_state_transitions_to_high_and_critical);
    RUN_TEST(test_load_hysteresis_prevents_rapid_oscillation);
    RUN_TEST(test_queue_load_thresholds_are_independent);
    RUN_TEST(test_high_load_suppresses_low_importance_events);
    RUN_TEST(test_critical_load_suppresses_more_aggressively);
    RUN_TEST(test_high_importance_events_are_never_suppressed);
    RUN_TEST(test_processing_state_transitions_are_logged);
    RUN_TEST(test_periodic_normal_state_logging_is_suppressed);
    RUN_TEST(test_final_summary_calculations_and_format);
    return UNITY_END();
}
