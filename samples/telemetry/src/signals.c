/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The made-up signals of a small device. It heats, and then pumps until it finds fluid. */

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <bridle/telemetry/telemetry.h>

#define TEMPERATURE_PERIOD_US 100000
#define POSITION_PERIOD_US    20000
#define ADC_PERIOD_US         10000

#define AMBIENT          22.0f
#define TARGET           65.0f
#define FLUID_STEPS      800
#define STEPS_PER_PERIOD 4
#define REST_SECONDS     3

TELEMETRY_GROUP_DEFINE(temperature, "temperature", TELEMETRY_F32, TEMPERATURE_PERIOD_US,
		       TELEMETRY_CHANNEL("block", "°C", 1.0f, 0.0f),
		       TELEMETRY_CHANNEL("chamber", "°C", 1.0f, 0.0f),
		       TELEMETRY_CHANNEL("ambient", "°C", 1.0f, 0.0f));
TELEMETRY_GROUP_DEFINE(position, "pump", TELEMETRY_I32, POSITION_PERIOD_US,
		       TELEMETRY_CHANNEL("position", "steps", 1.0f, 0.0f));
/* 12 bits for 3.3 V */
TELEMETRY_GROUP_DEFINE(adc, "adc", TELEMETRY_I16, ADC_PERIOD_US,
		       TELEMETRY_CHANNEL("detector", "V", 3.3f / 4096, 0.0f),
		       TELEMETRY_CHANNEL("signal", "V", 3.3f / 4096, 0.0f),
		       TELEMETRY_CHANNEL("pressure", "bar", 0.001f, -1.0f),
		       TELEMETRY_CHANNEL("supply", "V", 0.01f, 0.0f));

TELEMETRY_STATE_DEFINE(heater_state, "heater", "state");
TELEMETRY_STATE_DEFINE(pump_state, "pump", "state");

static atomic_t steps;
static atomic_t pump_moves;

/* A small random number */
static int noise(int amplitude)
{
	static uint32_t seed = 1;

	seed = seed * 1103515245U + 12345U;

	return (int)((seed >> 16) % (2 * amplitude + 1)) - amplitude;
}

/* In an interrupt, as a step counter that a timer reads */
static void sample_position(struct k_timer *timer)
{
	int32_t raw;

	ARG_UNUSED(timer);
	if (atomic_get(&pump_moves)) {
		atomic_add(&steps, STEPS_PER_PERIOD);
	}
	raw = atomic_get(&steps);
	telemetry_samples(&position, telemetry_now(), &raw, 1);
}

/* In an interrupt, as the end of an ADC conversion */
static void sample_adc(struct k_timer *timer)
{
	bool fluid = atomic_get(&steps) >= FLUID_STEPS;
	int16_t raw[] = {
		(fluid ? 2900 : 620) + noise(25),
		(fluid ? 1500 : 400) + noise(12),
		(atomic_get(&pump_moves) ? 1350 : 1000) + noise(4),
		1200 + noise(1),
	};

	ARG_UNUSED(timer);
	telemetry_samples(&adc, telemetry_now(), raw, 1);
}

static K_TIMER_DEFINE(position_timer, sample_position, NULL);
static K_TIMER_DEFINE(adc_timer, sample_adc, NULL);
static K_TIMER_DEFINE(temperature_timer, NULL, NULL);

static float block = AMBIENT;
static float chamber = AMBIENT;

/* Wait for the next period, and sample the temperatures. */
static void next_temperature(bool heats)
{
	float raw[3];

	(void)k_timer_status_sync(&temperature_timer);
	block += ((heats ? TARGET + 1.0f : AMBIENT) - block) / 20.0f;
	chamber += (block - chamber) / 10.0f;
	raw[0] = block;
	raw[1] = chamber;
	raw[2] = AMBIENT;
	telemetry_samples(&temperature, telemetry_now(), raw, 1);
}

static void run(int number)
{
	telemetry_event(telemetry_now(), "sample", "start", telemetry_integer(number));

	telemetry_state_set(&heater_state, telemetry_now(), telemetry_text("heating"));
	while (chamber < TARGET - 1.0f) {
		next_temperature(true);
	}
	telemetry_state_set(&heater_state, telemetry_now(), telemetry_text("holding"));

	atomic_clear(&steps);
	atomic_set(&pump_moves, true);
	telemetry_state_set(&pump_state, telemetry_now(), telemetry_text("moving"));
	while (atomic_get(&steps) < FLUID_STEPS) {
		next_temperature(true);
	}
	atomic_set(&pump_moves, false);
	telemetry_event(telemetry_now(), "measure", "fluid", telemetry_boolean(true));
	telemetry_state_set(&pump_state, telemetry_now(), telemetry_text("idle"));

	telemetry_state_set(&heater_state, telemetry_now(), telemetry_text("off"));
	for (int i = 0; i < REST_SECONDS * USEC_PER_SEC / TEMPERATURE_PERIOD_US; i++) {
		next_temperature(false);
	}
	telemetry_event(telemetry_now(), "sample", "end", telemetry_text("done"));
}

int main(void)
{
	telemetry_state_set(&heater_state, telemetry_now(), telemetry_text("off"));
	telemetry_state_set(&pump_state, telemetry_now(), telemetry_text("idle"));

	k_timer_start(&position_timer, K_USEC(POSITION_PERIOD_US), K_USEC(POSITION_PERIOD_US));
	k_timer_start(&adc_timer, K_USEC(ADC_PERIOD_US), K_USEC(ADC_PERIOD_US));
	k_timer_start(&temperature_timer, K_USEC(TEMPERATURE_PERIOD_US),
		      K_USEC(TEMPERATURE_PERIOD_US));

	for (int number = 1; true; number++) {
		run(number);
	}

	return 0;
}
