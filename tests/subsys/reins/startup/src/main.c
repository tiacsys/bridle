/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/ztest.h>

#include <bridle/reins/reins.h>

#include "reins_internal.h"

/**
 * @defgroup bridle_reins_startup_tests Reins Startup Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

static int good_calls;
static int failing_calls;
static bool running_in_handler;

REINS_TEXT_DEFINE(plain_title, "Plain");

static int open_page(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

REINS_APP_DEFINE(plain, &plain_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(plain, main, &plain_title, struct reins_no_state, .open = open_page);

#if defined(CONFIG_TEST_BROKEN_DEFAULT_PAGE)
REINS_APP_DEFINE(broken, &plain_title, "missing", struct reins_no_state);
REINS_PAGE_DEFINE(broken, main, &plain_title, struct reins_no_state, .open = open_page);
#endif

#if defined(CONFIG_TEST_BROKEN_OPEN)
REINS_PAGE_DEFINE(plain, broken, &plain_title, struct reins_no_state);
#endif

#if defined(CONFIG_TEST_APP_WITHOUT_TITLE)
REINS_APP_DEFINE(broken, NULL, "main", struct reins_no_state);
REINS_PAGE_DEFINE(broken, main, &plain_title, struct reins_no_state, .open = open_page);
#endif

#if defined(CONFIG_TEST_PAGE_WITHOUT_TITLE)
REINS_PAGE_DEFINE(plain, broken, NULL, struct reins_no_state, .open = open_page);
#endif

static int good_handler(void)
{
	good_calls++;
	running_in_handler = reins_is_running();

	return 0;
}

static int failing_handler(void)
{
	failing_calls++;

	return -EIO;
}

REINS_STARTUP_DEFINE(good, good_handler);
REINS_STARTUP_DEFINE(failing, failing_handler);

static int expected_error(void)
{
	if (IS_ENABLED(CONFIG_TEST_APP_WITHOUT_TITLE) ||
	    IS_ENABLED(CONFIG_TEST_PAGE_WITHOUT_TITLE)) {
		return -EINVAL;
	}
	if (IS_ENABLED(CONFIG_TEST_BROKEN_OPEN)) {
		return -EINVAL;
	}
	if (IS_ENABLED(CONFIG_TEST_BROKEN_DEFAULT_PAGE) ||
	    reins_page_find(CONFIG_REINS_HOME) == NULL) {
		return -ENOENT;
	}

	return 0;
}

/**
 * @brief The check of the configuration finds the error of this image
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_check)
{
	zassert_equal(reins_registry_check(), expected_error());
}

/**
 * @brief Every startup handler runs once, but only without an error
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_handlers)
{
	int expected = expected_error() == 0 ? 1 : 0;

	zassert_equal(good_calls, expected);
	zassert_equal(failing_calls, expected);
	zassert_false(running_in_handler);
	zassert_equal(reins_is_running(), expected == 1);
}

ZTEST_SUITE(reins_startup, NULL, NULL, NULL, NULL, NULL);
