# Fault scenarios

## Sensor scenarios

### NORMAL

Temperature, vibration, and voltage perform bounded random walks within safe
ranges. Small deterministic noise is controlled by the command-line seed.

### OVERHEATING

Temperature rises by 2.5 degrees Celsius per reading, with small noise. At a
500 ms period it crosses the configured warning and critical thresholds while
vibration and voltage remain normal.

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario overheating --seed 42
```

### OVERLOAD

OVERLOAD keeps the normal sensor-value model but changes timing defaults to
produce backpressure deterministically:

- sensor period: 20 ms
- processing artificial delay: 100 ms
- logging artificial delay: 50 ms

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario overload --duration-ms 15000
```

Explicit timing options override those scenario defaults:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario overload --duration-ms 15000 \
  --sensor-period-ms 10 \
  --processing-delay-ms 150 \
  --logging-delay-ms 75
```

Expected evidence includes rising queue high-water marks, sensor send failures,
dropped readings, NORMAL/HIGH/CRITICAL load transitions, and increasing
low-importance suppression. Overload alone does not enter safe mode.

## Watchdog fault injection

The `--freeze-task` option leaves the selected FreeRTOS task alive but stops
its useful work and heartbeat updates after `--freeze-after-ms`.

Processing failure:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario normal \
  --freeze-task processing --freeze-after-ms 5000
```

Sensor failure:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario normal \
  --freeze-task sensor --freeze-after-ms 5000
```

Either failure is detected by the Watchdog and enters safe mode once.

Logging failure:

```bash
/home/sanjay/edge-monitor-build/edge_monitor \
  --scenario normal \
  --freeze-task logging --freeze-after-ms 5000
```

The Watchdog reports this failure directly to `stderr`. Logging failure alone
does not enter safe mode, but queued events may eventually be dropped and the
drop counter increases.

Fault injection does not cancel pthreads, suspend the scheduler, or terminate
the process.
