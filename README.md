# Resilient RTOS-Based Edge Monitoring System

A software-only embedded systems project that runs the FreeRTOS kernel through
its GCC/POSIX port in WSL. It simulates an industrial motor, evaluates machine
health, detects task failures and queue overload, sheds noncritical work under
pressure, and produces measurable runtime evidence.

## Problem solved

Industrial edge devices must continue monitoring safely when sensor traffic
surges or a software task stops responding. This project demonstrates that
control pattern without hardware: deterministic sensors feed concurrent RTOS
tasks, a watchdog detects liveness failures, and an overload controller
protects critical events while exposing timing and queue behavior.

## Architecture

```text
Sensor Simulator
      |
      v
Sensor Task -- SensorReading queue --> Processing Task
      |                                      |
      | SystemEvent                          | SystemEvent
      +------------------+-------------------+
                         v
                    Event queue
                         |
                         v
                   Logging Task ----> terminal + log file

Watchdog Task <---- heartbeat table ---- Sensor / Processing / Logging
      |
      v
SystemState: NORMAL -> SAFE

Metrics Task <---- task timing + queue metrics ----> load shedding policy
```

Task priorities are explicit: Watchdog 4, Processing 3, Sensor 2, and
Logging/Metrics 1. Detailed design notes are in
[docs/architecture.md](docs/architecture.md).

## Main features

- Real FreeRTOS tasks, queues, mutexes, priorities, and periodic releases
- Deterministic temperature, vibration, and voltage simulation
- NORMAL, WARNING, CRITICAL, and SENSOR_FAULT motor classification
- Single-owner asynchronous terminal and file logging
- Heartbeats, watchdog timeouts, one-way safe mode, and task-freeze injection
- Per-task execution time, start delay, and deadline-miss metrics
- Per-queue depth, high-water, send/receive, full, and drop metrics
- NORMAL/HIGH/CRITICAL load states with hysteresis
- Pre-enqueue sampling of low-importance events during overload
- Duration-controlled runs with orderly log draining and a final summary
- Pure-C Unity tests for scheduler-independent logic

## Technology stack

- C11, GCC, CMake, and GDB
- FreeRTOS Kernel V11.3.0 with the official GCC/POSIX port
- Ubuntu on WSL 2
- Unity unit-test framework

## Build in WSL

From the repository root:

```bash
cmake -S . -B /home/sanjay/edge-monitor-build \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build /home/sanjay/edge-monitor-build --parallel
```

The first configure downloads the pinned FreeRTOS Kernel and Unity releases.

## Test

```bash
ctest --test-dir /home/sanjay/edge-monitor-build --output-on-failure
```

## Run

Normal baseline:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario normal \
  --seed 12345 \
  --duration-ms 15000
```

Deterministic overload:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario overload \
  --seed 12345 \
  --duration-ms 15000
```

Watchdog fault injection:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario normal \
  --freeze-task processing \
  --freeze-after-ms 5000 \
  --duration-ms 12000
```

Captured examples are documented in [results/README.md](results/README.md).

## Example final summary

```text
FINAL_SUMMARY runtime_ms=15500 mode=NORMAL load=CRITICAL executions=S:750,P:150,L:150,W:62 deadline_misses=S:0,P:4,L:0,W:0 max_exec_ms=S:1,P:101,L:51,W:1 max_start_delay_ms=S:2,P:35,L:18,W:1 sensor_queue_max=8 sensor_send_failures=593 sensor_readings_dropped=593 event_queue_max=32 event_send_failures=0 events_dropped=0 suppressed=712 critical_events_lost=0 safe_mode_entered=false safe_mode_reason="none"
```

Values are illustrative; exact counts depend on the host scheduler and selected
scenario.

## Limitations

- WSL/POSIX execution is a functional RTOS simulation, not hard real-time
  hardware.
- Timing includes Linux, WSL, Windows, terminal, and host-load jitter.
- The software watchdog cannot recover from a frozen scheduler, process crash,
  or host failure as an independent hardware watchdog could.
- Sensors, actuators, interrupts, DMA, and physical communication buses are
  simulated rather than hardware-backed.

## Key learning outcomes

- Designing concurrent embedded-C software around ownership and short critical
  sections
- Applying FreeRTOS scheduling, queue, mutex, heartbeat, and watchdog patterns
- Separating pure domain logic from RTOS integration for deterministic testing
- Measuring release latency, execution time, queue pressure, and overload
  response
- Preserving safety-critical events while degrading noncritical telemetry
  gracefully

More detail:
[design decisions](docs/design_decisions.md),
[fault scenarios](docs/fault_scenarios.md), and
[metrics and overload experiments](docs/metrics_and_overload.md).
