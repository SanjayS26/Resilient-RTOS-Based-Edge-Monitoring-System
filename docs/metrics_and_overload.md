# Metrics and overload experiments

## Runtime metric definitions

The Sensor, Processing, Logging, and Watchdog tasks each maintain:

- task identifier and configured expected period
- last start and finish timestamps
- last, minimum, maximum, and total execution time
- execution count and deadline-miss count
- maximum and total start delay

For release `n`:

```text
start_delay_ms = max(actual_start_ms - expected_start_ms, 0)
deadline_miss  = start_delay_ms > deadline_tolerance_ms
execution_ms   = finish_ms - actual_start_ms
```

The default deadline tolerance is 10 ms. Artificial processing and logging
delays are intentionally included in execution time. All cumulative `uint64_t`
counters and totals saturate at their maximum value rather than wrapping.

## Queue metric definitions

Both the SensorReading queue and SystemEvent queue report:

- current depth, capacity, and maximum observed depth
- successful and failed sends
- successful receives
- dropped items
- queue-full occurrences

Depth and capacity are sampled using `uxQueueMessagesWaiting` and
`uxQueueSpacesAvailable`. Since producers and consumers continue to run, a
snapshot is observational rather than an atomic view of the FreeRTOS queue
internals.

## Load-state policy

The default thresholds for each queue are:

| Transition | Queue usage |
|---|---:|
| NORMAL to HIGH | at least 70% |
| HIGH to NORMAL | below 60% |
| NORMAL/HIGH to CRITICAL | at least 90% |
| CRITICAL toward recovery | below 80% |

Either queue can raise the load state. Recovery requires both queues to fall
below the applicable exit threshold. On CRITICAL recovery, the controller
selects HIGH if either queue is still at its HIGH-enter threshold; otherwise
it selects NORMAL.

The Sensor and Event queue threshold structures are separate configuration
fields even though their defaults are currently identical.

Load state and system safety are deliberately independent:

```text
queue pressure -> NORMAL / HIGH / CRITICAL load state
heartbeat loss -> NORMAL / SAFE system mode
```

Queue pressure never enters safe mode.

## Event-load shedding

Events are classified before enqueue:

- high: CRITICAL/ERROR events, watchdog failures, and safe-mode events
- medium: warnings, load transitions, queue warnings, and metrics
- low: routine sensor readings and routine processing-state records

No events are intentionally suppressed in NORMAL. In HIGH, one of every five
low-importance events is retained. In CRITICAL, one of every twenty is
retained. High-importance events are never intentionally suppressed. If a
high-importance event still cannot be enqueued, it is printed directly to
`stderr` and counted as lost.

The Processing Task also reduces routine NORMAL-state logs: it preserves the
first state, every state transition, every non-NORMAL assessment, and one
NORMAL record per configured interval.

Sensor queue-full notifications are aggregated and attempted at most once per
1000 ms. Each warning reports all drops accumulated since the previous warning
attempt. Exact queue counters still update on every operation, so reducing
notifications does not hide overload magnitude or recursively flood the Event
queue.

## Reproducible experiments

Configure, build, and run all unit tests:

```bash
cmake -S . -B /home/sanjay/edge-monitor-build \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build /home/sanjay/edge-monitor-build --parallel
ctest --test-dir /home/sanjay/edge-monitor-build --output-on-failure
```

Normal baseline:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario normal \
  --seed 12345 \
  --duration-ms 15000
```

Built-in overload profile:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario overload \
  --seed 12345 \
  --duration-ms 15000
```

More aggressive custom overload:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario overload \
  --seed 12345 \
  --duration-ms 15000 \
  --sensor-period-ms 10 \
  --processing-delay-ms 150 \
  --logging-delay-ms 75
```

The built-in overload scenario applies 20/100/50 ms sensor, processing, and
logging timing only when the corresponding CLI value was not explicitly set.

## Reading the output

A periodic report has the following field groups:

```text
mode=<NORMAL|SAFE>
load=<NORMAL|HIGH|CRITICAL>
sensor_queue=<depth>/<capacity> max=<high-water> dropped=<count>
event_queue=<depth>/<capacity> max=<high-water> dropped=<count>
suppressed=<count> critical_lost=<count>
deadline_misses=S:<n>,P:<n>,L:<n>,W:<n>
max_exec_ms=S:<n>,P:<n>,L:<n>,W:<n>
max_start_delay_ms=S:<n>,P:<n>,L:<n>,W:<n>
```

The final line starts with `FINAL_SUMMARY` and adds per-task execution counts,
queue send failures, total dropped readings/events, whether safe mode was
entered, and its reason.

In a normal run, queue high-water marks and misses should generally remain low,
though WSL host scheduling can introduce occasional jitter. In overload, the
sensor queue should fill, dropped-reading and suppression counters should rise,
and load should transition to HIGH or CRITICAL. Exact counts depend on host
load and are not asserted as real-time guarantees.

## Limitations

- WSL and the FreeRTOS POSIX port are functional simulation environments, not
  hard real-time targets.
- Duration is evaluated by the Metrics Task on a control cadence of at most
  100 ms, so shutdown can begin up to one control period after the requested
  duration.
- The final runtime includes the configured shutdown grace period.
- Very large artificial delays can exceed the default 500 ms shutdown grace
  period; increase `DEFAULT_SHUTDOWN_GRACE_PERIOD_MS` for such experiments.
- A single experiment should remain shorter than a complete FreeRTOS tick
  counter wrap.
