#include "app_runtime.h"

#include "FreeRTOS.h"
#include "semphr.h"
#include "task.h"

uint64_t app_runtime_ticks_to_ms(TickType_t ticks)
{
    return ((uint64_t)ticks * 1000ULL) /
           (uint64_t)configTICK_RATE_HZ;
}

TickType_t app_runtime_ms_to_ticks(uint32_t milliseconds)
{
    TickType_t ticks = pdMS_TO_TICKS(milliseconds);

    if ((milliseconds > 0U) && (ticks == 0U)) {
        ticks = 1U;
    }
    return ticks;
}

uint64_t app_runtime_current_time_ms(void)
{
    return app_runtime_ticks_to_ms(xTaskGetTickCount());
}

bool app_runtime_update_heartbeat(
    AppContext *app,
    TaskId task_id,
    uint64_t timestamp_ms
)
{
    bool updated;

    if ((app == NULL) || (app->heartbeat_mutex == NULL)) {
        return false;
    }
    if (xSemaphoreTake(app->heartbeat_mutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    updated = heartbeat_table_update(
        &app->heartbeat_table,
        task_id,
        timestamp_ms
    );

    if (xSemaphoreGive(app->heartbeat_mutex) != pdTRUE) {
        return false;
    }
    return updated;
}

bool app_runtime_evaluate_heartbeat(
    AppContext *app,
    TaskId task_id,
    uint64_t current_time_ms,
    uint32_t timeout_ms,
    TaskHeartbeat *heartbeat,
    bool *is_stale
)
{
    bool found;

    if ((app == NULL) || (heartbeat == NULL) || (is_stale == NULL) ||
        (app->heartbeat_mutex == NULL)) {
        return false;
    }
    if (xSemaphoreTake(app->heartbeat_mutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    found = heartbeat_table_get(
        &app->heartbeat_table,
        task_id,
        heartbeat
    );
    if (found) {
        *is_stale = heartbeat_is_stale(
            heartbeat,
            current_time_ms,
            timeout_ms
        );
        found = heartbeat_table_set_health(
            &app->heartbeat_table,
            task_id,
            !(*is_stale)
        );
        heartbeat->healthy = !(*is_stale);
    }

    if (xSemaphoreGive(app->heartbeat_mutex) != pdTRUE) {
        return false;
    }
    return found;
}

bool app_runtime_is_safe_mode(AppContext *app)
{
    bool is_safe;

    if ((app == NULL) || (app->system_state_mutex == NULL)) {
        return true;
    }
    if (xSemaphoreTake(app->system_state_mutex, portMAX_DELAY) != pdTRUE) {
        return true;
    }

    is_safe = system_state_is_safe(&app->system_state);

    if (xSemaphoreGive(app->system_state_mutex) != pdTRUE) {
        return true;
    }
    return is_safe;
}

bool app_runtime_enter_safe_mode(
    AppContext *app,
    TaskId reason_source,
    const char *reason
)
{
    bool transitioned;

    if ((app == NULL) || (reason == NULL) ||
        (app->system_state_mutex == NULL)) {
        return false;
    }
    if (xSemaphoreTake(app->system_state_mutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    transitioned = system_state_enter_safe(
        &app->system_state,
        reason_source,
        reason
    );

    if (xSemaphoreGive(app->system_state_mutex) != pdTRUE) {
        return false;
    }
    return transitioned;
}

bool app_runtime_task_should_freeze(
    const AppContext *app,
    TaskId task_id,
    uint64_t current_time_ms
)
{
    if (app == NULL) {
        return false;
    }

    return (app->config.freeze_task == task_id) &&
           (current_time_ms >= (uint64_t)app->config.freeze_after_ms);
}

bool app_runtime_snapshot_system_state(
    AppContext *app,
    SystemState *state
)
{
    if ((app == NULL) || (state == NULL) ||
        (app->system_state_mutex == NULL)) {
        return false;
    }
    if (xSemaphoreTake(app->system_state_mutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    *state = app->system_state;

    if (xSemaphoreGive(app->system_state_mutex) != pdTRUE) {
        return false;
    }
    return true;
}

bool app_runtime_shutdown_requested(AppContext *app)
{
    bool requested;

    if ((app == NULL) || (app->shutdown_mutex == NULL)) {
        return true;
    }
    if (xSemaphoreTake(app->shutdown_mutex, portMAX_DELAY) != pdTRUE) {
        return true;
    }

    requested = app->shutdown_requested;

    if (xSemaphoreGive(app->shutdown_mutex) != pdTRUE) {
        return true;
    }
    return requested;
}

bool app_runtime_request_shutdown(AppContext *app)
{
    if ((app == NULL) || (app->shutdown_mutex == NULL)) {
        return false;
    }
    if (xSemaphoreTake(app->shutdown_mutex, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    app->shutdown_requested = true;
    return xSemaphoreGive(app->shutdown_mutex) == pdTRUE;
}
