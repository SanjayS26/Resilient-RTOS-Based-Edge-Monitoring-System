#ifndef EVENT_QUEUE_H
#define EVENT_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

#include "system_types.h"

typedef struct AppContext AppContext;

bool event_queue_publish(
    AppContext *app,
    uint64_t timestamp_ms,
    EventSeverity severity,
    EventType event_type,
    TaskId source_task,
    const char *format,
    ...
);
uint32_t event_queue_dropped_count(AppContext *app);
void event_queue_fallback(
    uint64_t timestamp_ms,
    TaskId source_task,
    EventSeverity severity,
    const char *message
);

#endif
