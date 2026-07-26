#include "event_logger.h"

#include <inttypes.h>
#include <stdio.h>

bool task_id_is_valid(TaskId task_id)
{
    return (task_id >= SENSOR_TASK) && (task_id <= SYSTEM_TASK);
}

const char *task_id_name(TaskId task_id)
{
    switch (task_id) {
        case SENSOR_TASK:
            return "SENSOR";
        case PROCESSING_TASK:
            return "PROCESSING";
        case LOGGING_TASK:
            return "LOGGING";
        case WATCHDOG_TASK:
            return "WATCHDOG";
        case METRICS_TASK:
            return "METRICS";
        case SYSTEM_TASK:
            return "SYSTEM";
        case TASK_ID_INVALID:
        case TASK_ID_COUNT:
        default:
            return "UNKNOWN";
    }
}

const char *event_severity_name(EventSeverity severity)
{
    switch (severity) {
        case EVENT_SEVERITY_INFO:
            return "INFO";
        case EVENT_SEVERITY_WARNING:
            return "WARNING";
        case EVENT_SEVERITY_CRITICAL:
            return "CRITICAL";
        case EVENT_SEVERITY_ERROR:
            return "ERROR";
        case EVENT_SEVERITY_COUNT:
        default:
            return "UNKNOWN";
    }
}

const char *event_type_name(EventType event_type)
{
    switch (event_type) {
        case EVENT_TYPE_SENSOR_READING:
            return "SENSOR_READING";
        case EVENT_TYPE_MOTOR_STATE:
            return "MOTOR_STATE";
        case EVENT_TYPE_WATCHDOG_FAILURE:
            return "WATCHDOG_FAILURE";
        case EVENT_TYPE_SAFE_MODE:
            return "SAFE_MODE";
        case EVENT_TYPE_SYSTEM_STATUS:
            return "SYSTEM_STATUS";
        case EVENT_TYPE_SYSTEM_ERROR:
            return "SYSTEM_ERROR";
        case EVENT_TYPE_LOAD_STATE:
            return "LOAD_STATE";
        case EVENT_TYPE_METRICS_REPORT:
            return "METRICS_REPORT";
        case EVENT_TYPE_FINAL_SUMMARY:
            return "FINAL_SUMMARY";
        case EVENT_TYPE_QUEUE_WARNING:
            return "QUEUE_WARNING";
        case EVENT_TYPE_COUNT:
        default:
            return "UNKNOWN";
    }
}

bool system_event_init(
    SystemEvent *event,
    uint64_t timestamp_ms,
    EventSeverity severity,
    EventType event_type,
    TaskId source_task,
    const char *message
)
{
    int written;

    if ((event == NULL) || (message == NULL)) {
        return false;
    }

    event->timestamp_ms = timestamp_ms;
    event->severity = severity;
    event->event_type = event_type;
    event->source_task = source_task;

    written = snprintf(event->message, sizeof(event->message), "%s", message);
    return (written >= 0) && ((size_t)written < sizeof(event->message));
}

bool system_event_format(
    const SystemEvent *event,
    char *destination,
    size_t destination_size
)
{
    int written;

    if ((event == NULL) || (destination == NULL) ||
        (destination_size == 0U)) {
        return false;
    }

    written = snprintf(
        destination,
        destination_size,
        "[%08" PRIu64 " ms] [%s] [%s] %s",
        event->timestamp_ms,
        task_id_name(event->source_task),
        event_severity_name(event->severity),
        event->message
    );

    return (written >= 0) && ((size_t)written < destination_size);
}
