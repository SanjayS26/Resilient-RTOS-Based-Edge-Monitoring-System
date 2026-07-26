# Design decisions

## FreeRTOS GCC/POSIX under WSL 2

The project uses the official `GCC_POSIX` port from the FreeRTOS Kernel
repository. WSL provides its expected Linux/POSIX environment and preserves a
GCC/CMake workflow that transfers naturally to later embedded cross-compilers.

FreeRTOS Kernel is fetched by CMake and pinned to the `V11.3.0` release rather
than a moving branch.

The simulator demonstrates FreeRTOS API behavior but does not provide hard
real-time guarantees. Host scheduling and terminal I/O affect timing.

## Pure-C domain core

Sensor generation, threshold classification, heartbeat age evaluation,
safe-mode transitions, and event formatting do not include RTOS headers. The
RTOS layer supplies queue and mutex synchronization around those operations.

## Explicit validity flags

Each sensor has a validity bit, avoiding sentinel values such as `-999`.
Non-finite and out-of-plausible-range values are rejected as an additional
defensive check.

## Deterministic pseudo-random generation

A small xorshift32 generator is local to each simulator instance. The same
nonzero seed produces the same sequence, which keeps unit tests repeatable.

## Single-owner asynchronous logging

Sensor and Processing publish fixed-size `SystemEvent` values and never perform
terminal or file I/O. Only the Logging Task owns the log file. This avoids
blocking higher-priority monitoring work and removes the need for a file mutex.

If the event queue is full, the event is counted as dropped. Events use FIFO
ordering; a failed CRITICAL or ERROR enqueue is printed directly to `stderr`
so the most important failure remains visible.

## Mutex-protected heartbeat table

A three-record table was chosen instead of a heartbeat queue. The table gives
the Watchdog a direct current snapshot and needs only short, bounded copy and
update operations under one mutex. No task performs I/O while holding it.

## One-way safe-mode state

`SystemState` transitions from NORMAL to SAFE at most once. A separate mutex
serializes the transition and preserves the first reason. Sensor and Processing
remain scheduled and responsive in safe mode, but stop their normal work.

## Simulated versus hardware watchdog

The Watchdog Task is software scheduled by the same host process as the tasks
it monitors. It demonstrates liveness policy and safe-state coordination, but
cannot recover from a frozen scheduler, process crash, or host failure. A real
hardware watchdog is an independent peripheral that must be serviced before a
deadline and can reset or otherwise force hardware into a safe condition.

## Release timing and deadline definition

Periodic tasks use `vTaskDelayUntil`, which keeps releases tied to an absolute
FreeRTOS tick schedule instead of accumulating execution-time drift. Tick-to-ms
and ms-to-tick conversion live in `app_runtime.c`.

A start delay is `max(actual_start - expected_start, 0)`. A deadline miss is
counted only when that delay is greater than the configured tolerance. This is
a release-latency metric, not a claim that the WSL simulator is hard real time.

## Queue-driven load state

Sensor and event queues have independent enter/exit threshold sets. Either
queue can raise the state to HIGH or CRITICAL; both must fall below their exit
thresholds before the state recovers. This hysteresis prevents rapid state
oscillation near a threshold.

Load does not trigger safe mode. Safe mode remains reserved for watchdog
liveness failures.

## Shedding before enqueue

Under HIGH and CRITICAL load, only low-importance telemetry is sampled, and
the suppression decision happens before the event is formatted and enqueued.
CRITICAL/ERROR, watchdog, and safe-mode events are never intentionally
suppressed. A high-importance enqueue failure uses the direct `stderr`
fallback and increments a separate loss counter.

## Monitoring synchronization and counter lifetime

One short-duration mutex protects the monitoring snapshot. No lock is held
during event formatting or I/O. Long-lived counters use saturating `uint64_t`
arithmetic so an experiment cannot silently wrap a count back to zero.

The POSIX port's finite `TickType_t` still wraps. Periodic scheduling uses
FreeRTOS's wrap-aware delay API; timestamp and execution subtraction assume an
individual experiment does not span a complete tick-counter wrap.
