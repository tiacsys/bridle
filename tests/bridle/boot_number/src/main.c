/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/init.h>
#include <zephyr/ztest.h>

#include <bridle/boot_number.h>

static uint64_t early;

static int read_early(void)
{
	early = boot_number_get();

	return 0;
}

SYS_INIT(read_early, APPLICATION, 0);

ZTEST(boot_number, test_number_stays_the_same)
{
	uint64_t number = boot_number_get();

	/* The script in pytest/ reads this line. */
	TC_PRINT("boot number %012llx\n", number);
	zassert_between_inclusive(number, 1, BIT64_MASK(48));
	zassert_equal(early, number);
	k_msleep(10);
	zassert_equal(boot_number_get(), number);
}

ZTEST_SUITE(boot_number, NULL, NULL, NULL, NULL, NULL);
