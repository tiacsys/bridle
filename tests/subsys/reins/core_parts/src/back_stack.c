/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include "reins_back_stack.h"

/**
 * @defgroup bridle_reins_core_parts_tests Reins Core Parts Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

static void push(uint16_t focus)
{
	struct reins_record record = {.focus = focus};

	reins_back_stack_push(&record);
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	reins_back_stack_clear();
}

/**
 * @brief The newest record comes first, and an empty stack has none
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_back_stack, test_order)
{
	zassert_is_null(reins_back_stack_top());
	reins_back_stack_pop();

	push(1);
	push(2);
	zassert_equal(reins_back_stack_top()->focus, 2);
	reins_back_stack_pop();
	zassert_equal(reins_back_stack_top()->focus, 1);
	reins_back_stack_pop();
	zassert_is_null(reins_back_stack_top());
}

/**
 * @brief A full stack drops the oldest records
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_back_stack, test_full)
{
	for (int i = 1; i <= 5; i++) {
		push(i);
	}

	for (int i = 5; i > 5 - CONFIG_REINS_BACK_STACK_SIZE; i--) {
		zassert_equal(reins_back_stack_top()->focus, i);
		reins_back_stack_pop();
	}
	zassert_is_null(reins_back_stack_top());
}

/**
 * @brief The records have numbers that start at the oldest one, also after it was dropped
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_back_stack, test_count)
{
	zassert_equal(reins_back_stack_count(), 0);

	push(1);
	push(2);
	zassert_equal(reins_back_stack_count(), 2);
	zassert_equal(reins_back_stack_at(0)->focus, 1);
	zassert_equal(reins_back_stack_at(1)->focus, 2);

	for (int i = 3; i <= CONFIG_REINS_BACK_STACK_SIZE + 1; i++) {
		push(i);
	}
	zassert_equal(reins_back_stack_count(), CONFIG_REINS_BACK_STACK_SIZE);
	zassert_equal(reins_back_stack_at(0)->focus, 2);
}

ZTEST_SUITE(reins_back_stack, NULL, NULL, before, NULL, NULL);
