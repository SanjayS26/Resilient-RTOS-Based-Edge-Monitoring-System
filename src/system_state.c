#include "system_state.h"

#include <stddef.h>
#include <stdio.h>

#include "event_logger.h"

void system_state_init(SystemState *state)
{
    if (state == NULL) {
        return;
    }

    *state = (SystemState) {
        .mode = SYSTEM_MODE_NORMAL,
        .reason_source = SYSTEM_TASK,
        .reason = ""
    };
}

bool system_state_enter_safe(
    SystemState *state,
    TaskId reason_source,
    const char *reason
)
{
    int written;

    if ((state == NULL) || (reason == NULL) ||
        !task_id_is_valid(reason_source) ||
        (state->mode == SYSTEM_MODE_SAFE)) {
        return false;
    }

    written = snprintf(state->reason, sizeof(state->reason), "%s", reason);
    if (written < 0) {
        return false;
    }

    state->mode = SYSTEM_MODE_SAFE;
    state->reason_source = reason_source;
    return true;
}

bool system_state_is_safe(const SystemState *state)
{
    return (state != NULL) && (state->mode == SYSTEM_MODE_SAFE);
}
