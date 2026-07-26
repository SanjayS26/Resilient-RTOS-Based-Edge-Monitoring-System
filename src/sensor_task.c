#include "app_tasks.h"

#include <inttypes.h>
#include <stdint.h>

#include "app_runtime.h"
#include "event_queue.h"
#include "monitoring_runtime.h"
#include "queue_metrics.h"
#include "task.h"

enum {
    SENSOR_QUEUE_WARNING_INTERVAL_MS = 1000
};

void sensor_task(void *parameters)
{
    AppContext *app = (AppContext *)parameters;
    TickType_t last_wake_time;
    TickType_t period_ticks;
    QueueWarningAggregator queue_warning;

    configASSERT(app != NULL);
    configASSERT(app->sensor_queue != NULL);

    period_ticks = app_runtime_ms_to_ticks(app->config.sensor_period_ms);
    configASSERT(period_ticks > 0U);
    last_wake_time = xTaskGetTickCount();
    queue_warning_aggregator_init(
        &queue_warning,
        app_runtime_ticks_to_ms(last_wake_time)
    );

    for (;;) {
        const uint64_t now_ms = app_runtime_current_time_ms();
        const uint64_t expected_start_ms =
            app_runtime_ticks_to_ms(last_wake_time);

        if (app_runtime_shutdown_requested(app)) {
            vTaskDelete(NULL);
            continue;
        }

        if (app_runtime_task_should_freeze(app, SENSOR_TASK, now_ms)) {
            vTaskDelayUntil(&last_wake_time, period_ticks);
            continue;
        }

        if (!monitoring_task_record_start(
                app,
                SENSOR_TASK,
                expected_start_ms,
                now_ms)) {
            event_queue_fallback(
                now_ms,
                SENSOR_TASK,
                EVENT_SEVERITY_ERROR,
                "sensor_timing_start_failed"
            );
        }

        if (app->config.safe_mode_stops_sensor &&
            app_runtime_is_safe_mode(app)) {
            if (!app_runtime_update_heartbeat(app, SENSOR_TASK, now_ms)) {
                event_queue_fallback(
                    now_ms,
                    SENSOR_TASK,
                    EVENT_SEVERITY_ERROR,
                    "sensor_safe_mode_heartbeat_failed"
                );
            }
            if (!monitoring_task_record_finish(
                    app,
                    SENSOR_TASK,
                    app_runtime_current_time_ms())) {
                event_queue_fallback(
                    now_ms,
                    SENSOR_TASK,
                    EVENT_SEVERITY_ERROR,
                    "sensor_safe_mode_timing_finish_failed"
                );
            }
            vTaskDelayUntil(&last_wake_time, period_ticks);
            continue;
        }

        {
            SensorReading reading;

            if (sensor_simulator_next(
                    &app->simulator,
                    now_ms,
                    &reading)) {
                if (!event_queue_publish(
                        app,
                        now_ms,
                        EVENT_SEVERITY_INFO,
                        EVENT_TYPE_SENSOR_READING,
                        SENSOR_TASK,
                        "sequence=%" PRIu32
                        " temp=%.1fC vibration=%.1fmm/s voltage=%.1fV",
                        reading.sequence_number,
                        (double)reading.temperature_c,
                        (double)reading.vibration_mm_s,
                        (double)reading.voltage_v)) {
                    /* The event queue records the dropped event. */
                }

                const BaseType_t send_result = xQueueSend(
                    app->sensor_queue,
                    &reading,
                    0U
                );

                if (!monitoring_queue_record_send(
                        app,
                        QUEUE_ID_SENSOR_DATA,
                        app->sensor_queue,
                        send_result == pdPASS)) {
                    event_queue_fallback(
                        now_ms,
                        SENSOR_TASK,
                        EVENT_SEVERITY_ERROR,
                        "sensor_queue_metrics_update_failed"
                    );
                }

                if (send_result != pdPASS) {
                    uint64_t drops_since_warning;

                    if (queue_warning_aggregator_record_drop(
                            &queue_warning,
                            now_ms,
                            SENSOR_QUEUE_WARNING_INTERVAL_MS,
                            &drops_since_warning)) {
                        (void)event_queue_publish(
                            app,
                            now_ms,
                            EVENT_SEVERITY_WARNING,
                            EVENT_TYPE_QUEUE_WARNING,
                            SENSOR_TASK,
                            "sensor_queue_full drops_since_warning=%"
                            PRIu64,
                            drops_since_warning
                        );
                    }
                }
            } else {
                (void)event_queue_publish(
                    app,
                    now_ms,
                    EVENT_SEVERITY_ERROR,
                    EVENT_TYPE_SYSTEM_ERROR,
                    SENSOR_TASK,
                    "sensor_generation_failed"
                );
            }
        }

        if (!app_runtime_update_heartbeat(app, SENSOR_TASK, now_ms)) {
            event_queue_fallback(
                now_ms,
                SENSOR_TASK,
                EVENT_SEVERITY_ERROR,
                "sensor_heartbeat_update_failed"
            );
        }
        if (!monitoring_task_record_finish(
                app,
                SENSOR_TASK,
                app_runtime_current_time_ms())) {
            event_queue_fallback(
                now_ms,
                SENSOR_TASK,
                EVENT_SEVERITY_ERROR,
                "sensor_timing_finish_failed"
            );
        }
        vTaskDelayUntil(&last_wake_time, period_ticks);
    }
}
