# Captured results

These files provide reproducible evidence from duration-controlled runs:

- [normal_run.txt](normal_run.txt) demonstrates the steady-state baseline:
  deterministic sensor readings, normal motor classification, periodic task
  execution, low queue occupancy, and an orderly final summary.
- [overload_run.txt](overload_run.txt) demonstrates intentional backpressure:
  rising queue high-water marks, failed Sensor queue sends, dropped readings,
  HIGH/CRITICAL load transitions, and low-importance event suppression. Queue
  pressure does not enter safe mode.

Important fields to compare:

- `load` and `mode`
- `sensor_queue`, `event_queue`, and their `max` values
- `sensor_readings_dropped` and `events_dropped`
- `suppressed` and `critical_events_lost`
- per-task `executions`, `deadline_misses`, `max_exec_ms`, and
  `max_start_delay_ms`
- `safe_mode_entered` and `safe_mode_reason`

The captures come from the FreeRTOS GCC/POSIX port running in WSL. They
demonstrate behavior and instrumentation, but they are not hard real-time
measurements from embedded hardware.
