/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* There is no hardware: the fan is only a number and a line in the log. */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "fan.h"

LOG_MODULE_REGISTER(fan);

static atomic_t speed;

int fan_set(uint32_t percent)
{
	if (!IN_RANGE(percent, FAN_MIN_PERCENT, FAN_MAX_PERCENT)) {
		return -ERANGE;
	}
	atomic_set(&speed, percent);
	LOG_INF("%u %%", percent);

	return 0;
}

void fan_stop(void)
{
	atomic_clear(&speed);
	LOG_INF("Off");
}

uint32_t fan_get(void)
{
	return atomic_get(&speed);
}
