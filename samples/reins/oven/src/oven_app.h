/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * What all pages of the oven app share: its state, its rules, and texts that several files need.
 * This part of the app does not know LVGL, so a test can use it without a display.
 */

#ifndef OVEN_APP_H_
#define OVEN_APP_H_

#include <stdbool.h>

#include <bridle/reins/app.h>
#include <bridle/reins/text.h>

/** Shortest and longest baking time in minutes */
#define OVEN_MINUTES_MIN 1
#define OVEN_MINUTES_MAX 120

/**
 * @brief App state, it survives page changes
 *
 * A page gets it with REINS_APP_STATE(). It reads the members, but only changes them with the
 * functions below.
 */
struct oven {
	/** The baking time that the cook has set, in minutes */
	int minutes;
};

REINS_APP_DECLARE(oven, struct oven);

REINS_TEXT_DECLARE(oven_title);
REINS_TEXT_DECLARE(timer_title);
REINS_TEXT_DECLARE(oven_back);

/** @brief Set the baking time, limited to the range above. This does not start to bake. */
void oven_set_minutes(struct oven *oven, int minutes);

/**
 * @brief Make the baking time one step shorter or longer, within the same range
 *
 * A step is 1 minute up to 10 minutes, and 5 minutes above. Above 10 minutes, each step leads to
 * a multiple of 5 minutes.
 */
void oven_step_minutes(struct oven *oven, bool longer);

#endif /* OVEN_APP_H_ */
