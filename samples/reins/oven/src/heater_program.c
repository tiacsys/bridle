/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Shows everything that the heater can do, for a demonstration without a user. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include "heater.h"

/* Each step is long enough to reach the temperature and to stay there for a while. */
static const struct {
	bool on;
	int target;
	int32_t seconds;
} program[] = {
	{.on = true, .target = 180, .seconds = 30},
	{.on = true, .target = 100, .seconds = 20},
	{.on = false, .target = 100, .seconds = 15},
};

static void program_handler(struct k_work *work)
{
	static size_t current;

	heater_set_target(program[current].target);
	heater_switch(program[current].on);
	k_work_schedule(k_work_delayable_from_work(work), K_SECONDS(program[current].seconds));
	current = (current + 1) % ARRAY_SIZE(program);
}

static K_WORK_DELAYABLE_DEFINE(program_work, program_handler);

static int program_init(void)
{
	k_work_schedule(&program_work, K_NO_WAIT);

	return 0;
}

SYS_INIT(program_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
