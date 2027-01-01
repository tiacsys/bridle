/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The heater is only simulated, do not use this for a real one. */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <zephyr/zbus/zbus.h>

#include "heater.h"

#define ROOM_TEMPERATURE 20
#define DEFAULT_TARGET   180
#define MIN_TARGET       50
#define MAX_TARGET       250
#define STEP_PERIOD      K_MSEC(500)
#define STEP_DEGREES     5

ZBUS_CHAN_DEFINE(heater_channel, struct heater_status, NULL, NULL, ZBUS_OBSERVERS_EMPTY,
		 ZBUS_MSG_INIT(.temperature = ROOM_TEMPERATURE));

static atomic_t target = ATOMIC_INIT(DEFAULT_TARGET);

int heater_target(void)
{
	return atomic_get(&target);
}

void heater_set_target(int value)
{
	atomic_set(&target, CLAMP(value, MIN_TARGET, MAX_TARGET));
}

static void step_handler(struct k_work *work)
{
	static struct heater_status status = {.temperature = ROOM_TEMPERATURE};
	int difference = heater_target() - status.temperature;

	status.temperature += CLAMP(difference, -STEP_DEGREES, STEP_DEGREES);
	/* If this fails, the next value follows soon. */
	(void)zbus_chan_pub(&heater_channel, &status, K_MSEC(50));
	k_work_schedule(k_work_delayable_from_work(work), STEP_PERIOD);
}

static K_WORK_DELAYABLE_DEFINE(step_work, step_handler);

static int heater_init(void)
{
	k_work_schedule(&step_work, STEP_PERIOD);

	return 0;
}

SYS_INIT(heater_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
