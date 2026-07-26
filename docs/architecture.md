# System architecture

```text
Command-line configuration
          |
          v
  Sensor Simulator (pure C)
          |
          v
  Sensor Task, priority 2 --------> SensorReading queue
          |                                |
          | SystemEvent                    v
          +----------------------> Processing Task, priority 3
                                           |
                                           v
                                    SystemEvent queue
                                           |
                                           v
                                    Logging Task, priority 1
                                           |
                              +------------+-------------+
                              v                          v
                           terminal           results/edge_monitor.log

  Watchdog Task, priority 4 ---> heartbeat table ---> SystemState
  Metrics Task, priority 1  ---> monitoring state ---> periodic report
                                      |
                      runtime metrics + queue metrics + load policy
```

The Sensor Task owns the simulator state and produces one typed reading every
500 ms using `xTaskDelayUntil`. The Processing Task receives readings and
classifies them. Neither task performs terminal or file I/O.

Sensor and Processing publish fixed-size events to a second queue. Only the
Logging Task opens and writes the log file, so a file mutex would protect no
shared resource and is intentionally omitted. Event producers count full-queue
drops. A CRITICAL or ERROR event that cannot be queued is printed to `stderr`.

Sensor, Processing, Logging, and Watchdog use `vTaskDelayUntil` releases.
Processing and Logging poll their queues without blocking so their release
delay and execution time can be measured against explicit periods. Optional
artificial workload delays are part of the measured execution time.

Sensor, Processing, and Logging heartbeat records share one short-duration
mutex. The Watchdog copies one record while holding the mutex, then releases it
before formatting, queueing, or printing anything. System mode has a separate
mutex, preventing event I/O from extending a state lock's critical section.

One monitoring mutex protects runtime metrics, queue metric snapshots, the
load controller, and overload counters. Queue depths are observed only through
supported FreeRTOS queue APIs. Formatting and all terminal/file I/O happen
after the monitoring and state locks are released.

`sensor_simulator.c`, `health_monitor.c`, `heartbeat_monitor.c`,
`system_state.c`, `event_logger.c`, `runtime_metrics.c`, `queue_metrics.c`,
`load_manager.c`, and `metrics_report.c` contain no FreeRTOS dependencies.
This keeps metric math, hysteresis, sampling, and report generation testable
without starting the scheduler.
