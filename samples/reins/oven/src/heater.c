/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The service that does the actual work. It does not know that there is a
 * display. The heater is only simulated, do not use this for a real one.
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include "heater.h"

LOG_MODULE_REGISTER(heater_service);

#define STEP_PERIOD  K_MSEC(200)
#define STEP_DEGREES 2

static atomic_t temperature = ATOMIC_INIT(20);
static atomic_t target = ATOMIC_INIT(180);

static void step_handler(struct k_work *work)
{
	int old = atomic_get(&temperature);
	int goal = heater_target();
	int now = old + CLAMP(goal - old, -STEP_DEGREES, STEP_DEGREES);

	if (now != old) {
		atomic_set(&temperature, now);
		LOG_DBG("Temperature %d °C", now);
		if (now == goal) {
			LOG_INF("Target reached, %d °C", now);
		}
	}
	k_work_schedule(k_work_delayable_from_work(work), STEP_PERIOD);
}

static K_WORK_DELAYABLE_DEFINE(step_work, step_handler);

int heater_temperature(void)
{
	return atomic_get(&temperature);
}

int heater_target(void)
{
	return atomic_get(&target);
}

void heater_set_target(int value)
{
	int limited = CLAMP(value, HEATER_TARGET_MIN, HEATER_TARGET_MAX);

	atomic_set(&target, limited);
	LOG_INF("Target %d °C%s", limited, limited != value ? " (limit)" : "");
}

static int heater_init(void)
{
	k_work_schedule(&step_work, STEP_PERIOD);

	return 0;
}

SYS_INIT(heater_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
