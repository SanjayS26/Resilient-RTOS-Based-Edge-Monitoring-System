#include "sensor_simulator.h"

#include <stddef.h>

enum {
    INITIAL_SEQUENCE_NUMBER = 1U
};

static const float NORMAL_TEMP_MIN_C = 40.0F;
static const float NORMAL_TEMP_MAX_C = 55.0F;
static const float NORMAL_VIBRATION_MIN_MM_S = 1.5F;
static const float NORMAL_VIBRATION_MAX_MM_S = 2.8F;
static const float NORMAL_VOLTAGE_MIN_V = 225.0F;
static const float NORMAL_VOLTAGE_MAX_V = 235.0F;
static const float OVERHEATING_RISE_PER_READING_C = 2.5F;

static uint32_t next_random_u32(uint32_t *state)
{
    uint32_t value = *state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static float random_symmetric(uint32_t *state, float amplitude)
{
    const uint32_t sample = next_random_u32(state) & 0x00FFFFFFU;
    const float unit = (float)sample / 16777215.0F;

    return ((unit * 2.0F) - 1.0F) * amplitude;
}

static float clamp(float value, float minimum, float maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

bool sensor_simulator_init(
    SensorSimulator *simulator,
    SimulationScenario scenario,
    uint32_t random_seed
)
{
    if ((simulator == NULL) || (random_seed == 0U) ||
        ((scenario != SCENARIO_NORMAL) &&
         (scenario != SCENARIO_OVERHEATING) &&
         (scenario != SCENARIO_OVERLOAD))) {
        return false;
    }

    *simulator = (SensorSimulator) {
        .scenario = scenario,
        .random_state = random_seed,
        .next_sequence_number = INITIAL_SEQUENCE_NUMBER,
        .temperature_c = 45.0F,
        .vibration_mm_s = 2.1F,
        .voltage_v = 230.0F
    };

    return true;
}

bool sensor_simulator_next(
    SensorSimulator *simulator,
    uint64_t timestamp_ms,
    SensorReading *reading
)
{
    if ((simulator == NULL) || (reading == NULL)) {
        return false;
    }

    if (simulator->scenario != SCENARIO_OVERHEATING) {
        simulator->temperature_c = clamp(
            simulator->temperature_c +
                random_symmetric(&simulator->random_state, 0.35F),
            NORMAL_TEMP_MIN_C,
            NORMAL_TEMP_MAX_C
        );
    }

    simulator->vibration_mm_s = clamp(
        simulator->vibration_mm_s +
            random_symmetric(&simulator->random_state, 0.08F),
        NORMAL_VIBRATION_MIN_MM_S,
        NORMAL_VIBRATION_MAX_MM_S
    );
    simulator->voltage_v = clamp(
        simulator->voltage_v +
            random_symmetric(&simulator->random_state, 0.45F),
        NORMAL_VOLTAGE_MIN_V,
        NORMAL_VOLTAGE_MAX_V
    );

    *reading = (SensorReading) {
        .temperature_c = simulator->temperature_c +
                         random_symmetric(&simulator->random_state, 0.12F),
        .vibration_mm_s = simulator->vibration_mm_s,
        .voltage_v = simulator->voltage_v,
        .timestamp_ms = timestamp_ms,
        .sequence_number = simulator->next_sequence_number,
        .validity_flags = SENSOR_VALID_ALL
    };

    ++simulator->next_sequence_number;
    if (simulator->scenario == SCENARIO_OVERHEATING) {
        simulator->temperature_c += OVERHEATING_RISE_PER_READING_C;
    }
    return true;
}
