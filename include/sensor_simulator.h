#ifndef SENSOR_SIMULATOR_H
#define SENSOR_SIMULATOR_H

#include <stdbool.h>
#include <stdint.h>

#include "system_types.h"

typedef struct {
    SimulationScenario scenario;
    uint32_t random_state;
    uint32_t next_sequence_number;
    float temperature_c;
    float vibration_mm_s;
    float voltage_v;
} SensorSimulator;

bool sensor_simulator_init(
    SensorSimulator *simulator,
    SimulationScenario scenario,
    uint32_t random_seed
);

bool sensor_simulator_next(
    SensorSimulator *simulator,
    uint64_t timestamp_ms,
    SensorReading *reading
);

#endif

