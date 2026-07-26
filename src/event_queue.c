#include "event_queue.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "queue.h"

#include "app_tasks.h"
#include "event_logger.h"
#include "load_manager.h"
#include "monitoring_runtime.h"

enum {
    FALLBACK_LINE_LENGTH = SYSTEM_EVENT_MESSAGE_LENGTH + 96
};

static void record_critical_drop_or_report(
    AppContext *app,
    uint64_t timestamp_ms,
    TaskId source_task
)
{
    if (!monitoring_record_critical_event_drop(app)) {
        event_queue_fallback(
            timestamp_ms,
            source_task,
            EVENT_SEVERITY_ERROR,
            "critical_event_drop_counter_update_failed"
        );
    }
}

void event_queue_fallback(
    uint64_t timestamp_ms,
    TaskId source_task,
    EventSeverity severity,
    const char *message
)
{
    SystemEvent event;
    char line[FALLBACK_LINE_LENGTH];
    int output_result;

    if (!system_event_init(
            &event,
            timestamp_ms,
            severity,
            EVENT_TYPE_SYSTEM_ERROR,
            source_task,
            (message != NULL) ? message : "unspecified_error") ||
        !system_event_format(&event, line, sizeof(line))) {
        output_result = fprintf(
            stderr,
            "[%08llu ms] [SYSTEM] [ERROR] fallback_format_failed\n",
            (unsigned long long)timestamp_ms
        );
    } else {
        output_result = fprintf(stderr, "%s\n", line);
    }

    if ((output_result >= 0) && (fflush(stderr) != 0)) {
        clearerr(stderr);
    }
}

bool event_queue_publish(
    AppContext *app,
    uint64_t timestamp_ms,
    EventSeverity severity,
    EventType event_type,
    TaskId source_task,
    const char *format,
    ...
)
{
    const EventImportance importance = event_importance_classify(
        severity,
        event_type,
        source_task
    );
    SystemEvent event;
    BaseType_t send_result;
    bool suppress;
    va_list arguments;
    int written;

    if ((app == NULL) || (app->event_queue == NULL) || (format == NULL)) {
        return false;
    }

    if (!monitoring_should_suppress_event(
            app,
            importance,
            &suppress)) {
        event_queue_fallback(
            timestamp_ms,
            source_task,
            EVENT_SEVERITY_ERROR,
            "event_suppression_decision_failed"
        );
        suppress = false;
    }
    if (suppress) {
        return true;
    }

    event.timestamp_ms = timestamp_ms;
    event.severity = severity;
    event.event_type = event_type;
    event.source_task = source_task;

    va_start(arguments, format);
    written = vsnprintf(
        event.message,
        sizeof(event.message),
        format,
        arguments
    );
    va_end(arguments);

    if ((written < 0) ||
        ((size_t)written >= sizeof(event.message))) {
        if (importance == EVENT_IMPORTANCE_HIGH) {
            record_critical_drop_or_report(
                app,
                timestamp_ms,
                source_task
            );
            event_queue_fallback(
                timestamp_ms,
                source_task,
                severity,
                "critical_event_format_failed"
            );
        }
        return false;
    }

    send_result = xQueueSend(app->event_queue, &event, 0U);
    if (!monitoring_queue_record_send(
            app,
            QUEUE_ID_EVENT_LOGGING,
            app->event_queue,
            send_result == pdPASS)) {
        event_queue_fallback(
            timestamp_ms,
            SYSTEM_TASK,
            EVENT_SEVERITY_ERROR,
            "event_queue_metrics_update_failed"
        );
    }

    if (send_result == pdPASS) {
        return true;
    }

    if (importance == EVENT_IMPORTANCE_HIGH) {
        record_critical_drop_or_report(
            app,
            timestamp_ms,
            source_task
        );
        event_queue_fallback(
            timestamp_ms,
            source_task,
            severity,
            event.message
        );
    }
    return false;
}

uint32_t event_queue_dropped_count(AppContext *app)
{
    MonitoringSnapshot snapshot;
    const uint64_t dropped = monitoring_snapshot(app, &snapshot)
        ? snapshot.event_queue.dropped_item_count
        : 0U;

    return (dropped > UINT32_MAX) ? UINT32_MAX : (uint32_t)dropped;
}
