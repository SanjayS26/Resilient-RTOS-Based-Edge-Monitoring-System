#ifndef SYSTEM_STATE_H
#define SYSTEM_STATE_H

#include <stdbool.h>

#include "system_types.h"

void system_state_init(SystemState *state);
bool system_state_enter_safe(
    SystemState *state,
    TaskId reason_source,
    const char *reason
);
bool system_state_is_safe(const SystemState *state);

#endif
