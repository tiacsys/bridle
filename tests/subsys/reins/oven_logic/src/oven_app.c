/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The state of the oven app and its rules */

#include <limits.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/reins/reins.h>

#include "oven_app.h"

/**
 * @defgroup bridle_reins_oven_logic_tests Reins Oven Logic Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/**
 * @brief The baking time has a start value before the cook sets one
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_oven_app, test_start_value)
{
	struct oven oven = {0};

	zassert_not_null(_reins_app_oven.init);
	_reins_app_oven.init(&oven);
	zassert_equal(oven.minutes, 30);
}

/**
 * @brief The baking time stays in its limits, whatever a page asks for
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_oven_app, test_limits)
{
	static const struct {
		int wanted;
		int minutes;
	} cases[] = {
		{INT_MIN, 1}, {-1, 1},    {0, 1},     {1, 1},     {2, 2},
		{45, 45},     {119, 119}, {120, 120}, {121, 120}, {INT_MAX, 120},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		struct oven oven = {0};

		oven_set_minutes(&oven, c->wanted);
		zassert_equal(oven.minutes, c->minutes, "%d instead of %d for %d", oven.minutes,
			      c->minutes, c->wanted);
	}
}

/**
 * @brief A step is small for short baking times, and the steps stop at the limits
 *
 * Above 10 minutes, a step leads to a multiple of 5 minutes, also if another page has set a baking
 * time in between.
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_oven_app, test_steps)
{
	static const struct {
		int minutes;
		int shorter;
		int longer;
	} cases[] = {
		{1, 1, 2},    {2, 1, 3},    {9, 8, 10},   {10, 9, 15},     {11, 10, 15},
		{15, 10, 20}, {30, 25, 35}, {32, 30, 35}, {118, 115, 120}, {120, 115, 120},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		struct oven oven = {.minutes = c->minutes};

		oven_step_minutes(&oven, false);
		zassert_equal(oven.minutes, c->shorter, "%d, shorter than %d", oven.minutes,
			      c->minutes);
		oven.minutes = c->minutes;
		oven_step_minutes(&oven, true);
		zassert_equal(oven.minutes, c->longer, "%d, longer than %d", oven.minutes,
			      c->minutes);
	}
}

ZTEST_SUITE(reins_oven_app, NULL, NULL, NULL, NULL, NULL);
