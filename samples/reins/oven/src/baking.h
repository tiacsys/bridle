/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The baking time of the oven counts down, as others see it. It does not switch the heater,
 * do not use this for a real oven.
 */

#ifndef BAKING_H_
#define BAKING_H_

#include <stdbool.h>

#include <zephyr/zbus/zbus.h>

/** @brief Message on baking_channel */
struct baking_status {
	/** The baking time that was started, in minutes */
	int minutes;
	/** Minutes that are left, 0 while nothing bakes */
	int left;
	/** The baking time has just run out, it was not stopped */
	bool over;
};

/** The service publishes on this channel when it starts, stops, and after each minute. */
ZBUS_CHAN_DECLARE(baking_channel);

/** @brief Start to count down, from any thread. This replaces a baking time that runs. */
void baking_start(int minutes);

/** @brief Stop to count down, from any thread */
void baking_stop(void);

#endif /* BAKING_H_ */
