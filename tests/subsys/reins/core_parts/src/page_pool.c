/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#ifdef CONFIG_ASAN
#include <sanitizer/asan_interface.h>
#endif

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

/**
 * @brief Verify that nobody can write to the state of a closed page unnoticed.
 *
 * @details
 * With the address sanitizer, the unused memory is locked, and an access would stop the test.
 * So the test only asks the sanitizer whether the memory is locked. Otherwise the pool finds
 * the changed pattern.
 *
 * Arrange:
 * - Get two blocks, the second one with a size that is not a multiple of 8.
 *
 * Act:
 * - Write to all bytes of both blocks, free the first one and write to it again.
 * - Get a block again.
 *
 * Assert:
 * - The blocks can be used until they are freed, and up to their last byte.
 * - The access after that is noticed, also for the memory between the blocks.
 * - The error is reported only once, and the new block is zeroed.
 *
 * @see reins_page_pool_is_intact()
 *
 * @ingroup bridle_reins_core_parts_tests
 */
ZTEST(reins_page_pool, test_unused_memory)
{
	uint8_t *a = reins_page_pool_alloc(40);
	uint8_t *b = reins_page_pool_alloc(21);

	memset(a, 0xff, 40);
	memset(b, 0xff, 21);
	zassert_true(reins_page_pool_is_intact());

#if defined(CONFIG_ASAN)
	zassert_is_null(__asan_region_is_poisoned(a, 40));
	zassert_is_null(__asan_region_is_poisoned(b, 21));
	zassert_equal_ptr(__asan_region_is_poisoned(b, 22), b + 21);
	zassert_true(__asan_address_is_poisoned(a + 40));
	zassert_true(__asan_address_is_poisoned(b - 1));

	reins_page_pool_free(a);
	zassert_true(__asan_address_is_poisoned(a));
	zassert_true(__asan_address_is_poisoned(a + 39));
	zassert_is_null(__asan_region_is_poisoned(b, 21));
#elif defined(CONFIG_REINS_PAGE_POOL_CHECK)
	b[-1] = 0;
	zassert_false(reins_page_pool_is_intact(), "between the blocks");
	reins_page_pool_free(a);
	zassert_true(reins_page_pool_is_intact(), "reported twice");

	a[39] = 1;
	zassert_false(reins_page_pool_is_intact(), "after free");
#else
	reins_page_pool_free(a);
#endif

	a = reins_page_pool_alloc(40);
	zassert_true(reins_page_pool_is_intact());
	zassert_equal(a[39], 0);
	reins_page_pool_free(a);
	reins_page_pool_free(b);
}

ZTEST_SUITE(reins_page_pool, NULL, NULL, NULL, NULL, NULL);
