#ifndef EVENT_LOGGER_H
#define EVENT_LOGGER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "system_types.h"

bool system_event_init(
    SystemEvent *event,
    uint64_t timestamp_ms,
    EventSeverity severity,
    EventType event_type,
    TaskId source_task,
    const char *message
);

bool system_event_format(
    const SystemEvent *event,
    char *destination,
    size_t destination_size
);

bool task_id_is_valid(TaskId task_id);
const char *task_id_name(TaskId task_id);
const char *event_severity_name(EventSeverity severity);
const char *event_type_name(EventType event_type);

#endif
