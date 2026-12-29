/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef HEATER_H_
#define HEATER_H_

#include <zephyr/zbus/zbus.h>

/* What the heater publishes, twice per second */
struct heater_status {
	int temperature;
};

ZBUS_CHAN_DECLARE(heater_channel);

/* Both can be called from any thread. The heater limits the target. */
int heater_target(void);
void heater_set_target(int value);

#endif /* HEATER_H_ */
