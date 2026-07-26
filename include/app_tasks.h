#ifndef APP_TASKS_H
#define APP_TASKS_H

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"

#include "app_config.h"
#include "heartbeat_monitor.h"
#include "metrics_report.h"
#include "sensor_simulator.h"
#include "system_state.h"

enum {
    LOGGING_TASK_PRIORITY = 1,
    METRICS_TASK_PRIORITY = 1,
    SENSOR_TASK_PRIORITY = 2,
    PROCESSING_TASK_PRIORITY = 3,
    WATCHDOG_TASK_PRIORITY = 4,
    APPLICATION_TASK_STACK_WORDS = 4096
};

typedef struct AppContext {
    QueueHandle_t sensor_queue;
    QueueHandle_t event_queue;
    SemaphoreHandle_t heartbeat_mutex;
    SemaphoreHandle_t system_state_mutex;
    SemaphoreHandle_t monitoring_mutex;
    SemaphoreHandle_t shutdown_mutex;
    AppConfig config;
    SensorSimulator simulator;
    HeartbeatTable heartbeat_table;
    SystemState system_state;
    MonitoringState monitoring;
    bool shutdown_requested;
} AppContext;

void sensor_task(void *parameters);
void processing_task(void *parameters);
void logging_task(void *parameters);
void watchdog_task(void *parameters);
void metrics_task(void *parameters);

#endif
