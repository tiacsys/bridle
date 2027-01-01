/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/ztest.h>

#include "reins_page_pool.h"

#define POOL_SIZE CONFIG_REINS_PAGE_POOL_SIZE

/**
 * @brief Two blocks fit if they fill the pool exactly, and do not overlap
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_page_pool, test_two_blocks)
{
	uint8_t *a = reins_page_pool_alloc(40);
	uint8_t *b = reins_page_pool_alloc(POOL_SIZE - 40);

	zassert_not_null(a);
	zassert_not_null(b);
	zassert_true(a + 40 <= b || b + POOL_SIZE - 40 <= a);
	zassert_is_null(reins_page_pool_alloc(1), "third block");

	reins_page_pool_free(a);
	reins_page_pool_free(b);
}

/**
 * @brief A block that is too large for the rest of the pool is refused
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_page_pool, test_too_large)
{
	uint8_t *a = reins_page_pool_alloc(41);

	zassert_is_null(reins_page_pool_alloc(POOL_SIZE - 41), "rounding is ignored");
	reins_page_pool_free(a);

	zassert_is_null(reins_page_pool_alloc(POOL_SIZE + 1));
	a = reins_page_pool_alloc(POOL_SIZE);
	zassert_not_null(a);
	reins_page_pool_free(a);
}

/**
 * @brief Memory is zeroed and aligned, also when it is used again
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_page_pool, test_zeroed)
{
	static const uint8_t zero[24];

	for (int i = 0; i < 3; i++) {
		uint8_t *a = reins_page_pool_alloc(sizeof(zero));
		uint8_t *b = reins_page_pool_alloc(sizeof(zero) - 3);

		zassert_mem_equal(a, zero, sizeof(zero));
		zassert_mem_equal(b, zero, sizeof(zero) - 3);
		zassert_true(IS_ALIGNED(a, 8) && IS_ALIGNED(b, 8));
		memset(a, 0xff, sizeof(zero));
		memset(b, 0xff, sizeof(zero) - 3);

		reins_page_pool_free(a);
		reins_page_pool_free(b);
	}
}

/**
 * @brief The pool can always be used from both ends in turn
 *
 * Pages change like this: the new block is there before the old one is freed.
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_page_pool, test_alternating)
{
	uint8_t *old = reins_page_pool_alloc(POOL_SIZE / 2);

	for (int i = 0; i < 10; i++) {
		uint8_t *new = reins_page_pool_alloc(POOL_SIZE / 2);

		zassert_not_null(new, "round %d", i);
		reins_page_pool_free(old);
		old = new;
	}

	reins_page_pool_free(old);
}

/**
 * @brief Pages without a state have an address of their own
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_page_pool, test_no_state)
{
	uint8_t *a = reins_page_pool_alloc(0);
	uint8_t *b;

	zassert_not_null(a);
	zassert_is_null(reins_page_pool_alloc(POOL_SIZE));

	b = reins_page_pool_alloc(0);
	zassert_not_null(b);
	zassert_not_equal(a, b);

	reins_page_pool_free(b);
	reins_page_pool_free(a);
}

ZTEST_SUITE(reins_page_pool, NULL, NULL, NULL, NULL, NULL);
