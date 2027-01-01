/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The oven app without its pages, see oven_app.h */

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <reins_icons.h>

#include "oven_app.h"

/* The files of the pages use this log module, too. */
LOG_MODULE_REGISTER(oven_app, CONFIG_OVEN_LOG_LEVEL);

#define DEFAULT_MINUTES 30

/* Up to this baking time, a step is one minute */
#define SMALL_STEPS_UNTIL 10
/* Minutes of a step above that */
#define LARGE_STEP        5

REINS_TEXT_DEFINE(oven_title, "Oven");
REINS_TEXT_DEFINE(timer_title, "Timer");
REINS_TEXT_DEFINE(oven_back, "Back");

void oven_set_minutes(struct oven *oven, int minutes)
{
	oven->minutes = CLAMP(minutes, OVEN_MINUTES_MIN, OVEN_MINUTES_MAX);
}

void oven_step_minutes(struct oven *oven, bool longer)
{
	int minutes = oven->minutes;

	if (longer) {
		int step = minutes < SMALL_STEPS_UNTIL ? 1 : LARGE_STEP;

		minutes = ROUND_DOWN(minutes, step) + step;
	} else {
		int step = minutes <= SMALL_STEPS_UNTIL ? 1 : LARGE_STEP;

		minutes = ROUND_UP(minutes, step) - step;
	}
	oven_set_minutes(oven, minutes);
}

static void oven_init(void *state)
{
	oven_set_minutes(state, DEFAULT_MINUTES);
}

REINS_APP_DEFINE(oven, &oven_title, "main", struct oven, .order = CONFIG_OVEN_ORDER,
		 .hidden = IS_ENABLED(CONFIG_OVEN_HIDDEN), .icon = &icon_food, .init = oven_init);
