/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/sys/atomic.h>

#include "heater.h"

static atomic_t current_power;

int heater_set(int power)
{
	if (power < 0 || power > HEATER_POWER_MAX) {
		return -EINVAL;
	}
	atomic_set(&current_power, power);

	return 0;
}

int heater_get(void)
{
	return (int)atomic_get(&current_power);
}
