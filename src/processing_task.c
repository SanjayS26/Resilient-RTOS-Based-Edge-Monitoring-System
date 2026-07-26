#include "app_tasks.h"

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "app_runtime.h"
#include "event_queue.h"
#include "health_monitor.h"
#include "load_manager.h"
#include "monitoring_runtime.h"
#include "task.h"

static EventSeverity assessment_severity(MotorState state)
{
    switch (state) {
        case MOTOR_STATE_WARNING:
            return EVENT_SEVERITY_WARNING;
        case MOTOR_STATE_CRITICAL:
            return EVENT_SEVERITY_CRITICAL;
        case MOTOR_STATE_SENSOR_FAULT:
            return EVENT_SEVERITY_ERROR;
        case MOTOR_STATE_NORMAL:
        default:
            return EVENT_SEVERITY_INFO;
    }
}

static bool format_assessment_message(
    const SensorReading *reading,
    const HealthAssessment *assessment,
    char *message,
    size_t message_size
)
{
    int written;

    if (assessment->state == MOTOR_STATE_SENSOR_FAULT) {
        written = snprintf(
            message,
            message_size,
            "motor_state=SENSOR_FAULT cause_flags=0x%08" PRIx32,
            assessment->cause_flags
        );
    } else if ((assessment->cause_flags &
                HEALTH_CAUSE_TEMPERATURE_CRITICAL) != 0U) {
        written = snprintf(
            message,
            message_size,
            "motor_state=CRITICAL motor_overheating=%.1fC",
            (double)reading->temperature_c
        );
    } else if ((assessment->cause_flags &
                HEALTH_CAUSE_VIBRATION_CRITICAL) != 0U) {
        written = snprintf(
            message,
            message_size,
            "motor_state=CRITICAL critical_vibration=%.1fmm/s",
            (double)reading->vibration_mm_s
        );
    } else if ((assessment->cause_flags &
                HEALTH_CAUSE_VOLTAGE_CRITICAL) != 0U) {
        written = snprintf(
            message,
            message_size,
            "motor_state=CRITICAL critical_voltage=%.1fV",
            (double)reading->voltage_v
        );
    } else if ((assessment->cause_flags &
                HEALTH_CAUSE_TEMPERATURE_WARNING) != 0U) {
        written = snprintf(
            message,
            message_size,
            "motor_state=WARNING high_temperature=%.1fC",
            (double)reading->temperature_c
        );
    } else if ((assessment->cause_flags &
                HEALTH_CAUSE_VIBRATION_WARNING) != 0U) {
        written = snprintf(
            message,
            message_size,
            "motor_state=WARNING high_vibration=%.1fmm/s",
            (double)reading->vibration_mm_s
        );
    } else if ((assessment->cause_flags &
                HEALTH_CAUSE_VOLTAGE_WARNING) != 0U) {
        written = snprintf(
            message,
            message_size,
            "motor_state=WARNING voltage_warning=%.1fV",
            (double)reading->voltage_v
        );
    } else {
        written = snprintf(
            message,
            message_size,
            "motor_state=%s",
            motor_state_name(assessment->state)
        );
    }

    return (written >= 0) && ((size_t)written < message_size);
}

static void publish_assessment(
    AppContext *app,
    const SensorReading *reading,
    const HealthAssessment *assessment,
    uint64_t timestamp_ms
)
{
    char message[SYSTEM_EVENT_MESSAGE_LENGTH];

    if (!format_assessment_message(
            reading,
            assessment,
            message,
            sizeof(message))) {
        event_queue_fallback(
            timestamp_ms,
            PROCESSING_TASK,
            EVENT_SEVERITY_ERROR,
            "assessment_format_failed"
        );
        return;
    }

    (void)event_queue_publish(
        app,
        timestamp_ms,
        assessment_severity(assessment->state),
        EVENT_TYPE_MOTOR_STATE,
        PROCESSING_TASK,
        "%s",
        message
    );
}

void processing_task(void *parameters)
{
    AppContext *app = (AppContext *)parameters;
    TickType_t poll_ticks;
    TickType_t workload_delay_ticks;
    TickType_t last_wake_time;
    ProcessingLogPolicy log_policy;

    configASSERT(app != NULL);
    configASSERT(app->sensor_queue != NULL);

    poll_ticks = app_runtime_ms_to_ticks(
        app->config.task_control_poll_ms
    );
    workload_delay_ticks = app_runtime_ms_to_ticks(
        app->config.processing_delay_ms
    );
    configASSERT(poll_ticks > 0U);
    processing_log_policy_init(
        &log_policy,
        app->config.normal_state_log_interval
    );
    last_wake_time = xTaskGetTickCount();

    for (;;) {
        const uint64_t now_ms = app_runtime_current_time_ms();
        const uint64_t expected_start_ms =
            app_runtime_ticks_to_ms(last_wake_time);

        if (app_runtime_shutdown_requested(app)) {
            vTaskDelete(NULL);
            continue;
        }

        if (app_runtime_task_should_freeze(app, PROCESSING_TASK, now_ms)) {
            vTaskDelayUntil(&last_wake_time, poll_ticks);
            continue;
        }

        if (!monitoring_task_record_start(
                app,
                PROCESSING_TASK,
                expected_start_ms,
                now_ms)) {
            event_queue_fallback(
                now_ms,
                PROCESSING_TASK,
                EVENT_SEVERITY_ERROR,
                "processing_timing_start_failed"
            );
        }

        if (app->config.safe_mode_stops_processing &&
            app_runtime_is_safe_mode(app)) {
            if (!app_runtime_update_heartbeat(
                    app,
                    PROCESSING_TASK,
                    now_ms)) {
                event_queue_fallback(
                    now_ms,
                    PROCESSING_TASK,
                    EVENT_SEVERITY_ERROR,
                    "processing_safe_mode_heartbeat_failed"
                );
            }
            if (!monitoring_task_record_finish(
                    app,
                    PROCESSING_TASK,
                    app_runtime_current_time_ms())) {
                event_queue_fallback(
                    now_ms,
                    PROCESSING_TASK,
                    EVENT_SEVERITY_ERROR,
                    "processing_safe_mode_timing_finish_failed"
                );
            }
            vTaskDelayUntil(&last_wake_time, poll_ticks);
            continue;
        }

        {
            SensorReading reading;
            const BaseType_t receive_result = xQueueReceive(
                app->sensor_queue,
                &reading,
                0U
            );

            if (!monitoring_queue_record_receive(
                    app,
                    QUEUE_ID_SENSOR_DATA,
                    app->sensor_queue,
                    receive_result == pdPASS)) {
                event_queue_fallback(
                    now_ms,
                    PROCESSING_TASK,
                    EVENT_SEVERITY_ERROR,
                    "sensor_queue_receive_metrics_failed"
                );
            }

            if (receive_result == pdPASS) {
                const HealthAssessment assessment = health_monitor_assess(
                    &reading,
                    &app->config.thresholds,
                    &app->config.validation_limits
                );

                if (processing_log_policy_should_emit(
                        &log_policy,
                        assessment.state)) {
                    publish_assessment(
                        app,
                        &reading,
                        &assessment,
                        app_runtime_current_time_ms()
                    );
                }
            }
        }

        if (workload_delay_ticks > 0U) {
            vTaskDelay(workload_delay_ticks);
        }

        if (!app_runtime_update_heartbeat(
                app,
                PROCESSING_TASK,
                app_runtime_current_time_ms())) {
            event_queue_fallback(
                now_ms,
                PROCESSING_TASK,
                EVENT_SEVERITY_ERROR,
                "processing_heartbeat_update_failed"
            );
        }
        if (!monitoring_task_record_finish(
                app,
                PROCESSING_TASK,
                app_runtime_current_time_ms())) {
            event_queue_fallback(
                now_ms,
                PROCESSING_TASK,
                EVENT_SEVERITY_ERROR,
                "processing_timing_finish_failed"
            );
        }
        vTaskDelayUntil(&last_wake_time, poll_ticks);
    }
}
