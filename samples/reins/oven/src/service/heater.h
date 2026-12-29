/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The heater of the oven, as others see it. It is only simulated, do not use this for a
 * real one.
 */

#ifndef HEATER_H_
#define HEATER_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/zbus/zbus.h>

/** Lowest and highest target temperature in °C */
#define HEATER_TARGET_MIN 50
#define HEATER_TARGET_MAX 250

/** Temperature of the room in °C, the oven never gets colder */
#define HEATER_ROOM 20

/** @brief What the heater does at the moment */
enum heater_state {
	/** Switched off, the oven slowly gets as cold as the room */
	HEATER_OFF,
	/** The oven is colder than the target */
	HEATER_HEATING,
	/** The oven has the target temperature */
	HEATER_HOLDING,
	/** The oven is hotter than the target */
	HEATER_COOLING,
};

/** @brief Message on heater_channel */
struct heater_status {
	/** When the temperature was measured, in milliseconds since startup */
	int64_t time;
	/** Temperature in °C */
	int temperature;
	/** Target temperature in °C */
	int target;
	/** What the heater does */
	enum heater_state state;
};

/** The heater publishes its status here five times per second, and after each request. */
ZBUS_CHAN_DECLARE(heater_channel);

/** @brief Get the target temperature in °C, from any thread */
int heater_target(void);

/** @brief Set the target temperature, limited to the range above, from any thread */
void heater_set_target(int target);

/** @brief Switch the heater on or off, from any thread. It is on at startup. */
void heater_switch(bool on);

#endif /* HEATER_H_ */
