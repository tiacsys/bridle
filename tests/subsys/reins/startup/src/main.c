/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"
#include "reins_internal.h"

/**
 * @defgroup bridle_reins_startup_tests Reins Startup Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

static int good_calls;
static int failing_calls;
static int open_in_handler = -1;
static const char *visible_in_handler;

REINS_TEXT_DEFINE(plain_title, "Plain");

static int open_page(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

REINS_APP_DEFINE(plain, &plain_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(plain, main, &plain_title, struct reins_no_state, .open = open_page);
REINS_PAGE_DEFINE(plain, setup, &plain_title, struct reins_no_state, .open = open_page);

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

#if defined(CONFIG_TEST_WATCH_WITHOUT_UPDATE)
struct level {
	int value;
};

ZBUS_CHAN_DEFINE(water, struct level, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));
REINS_PAGE_WATCH(plain, main, water);
#endif

#if defined(CONFIG_TEST_LOST_OBSERVER)
struct level {
	int value;
};

static void listener(const struct zbus_channel *channel)
{
	ARG_UNUSED(channel);
}

static int update_page(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	ARG_UNUSED(ctx);
	ARG_UNUSED(channel);

	return 0;
}

ZBUS_LISTENER_DEFINE(service, listener);
ZBUS_CHAN_DEFINE(temp, struct level, NULL, NULL, ZBUS_OBSERVERS(service), ZBUS_MSG_INIT(0));
ZBUS_CHAN_DEFINE(temperature, struct level, NULL, NULL, ZBUS_OBSERVERS(service), ZBUS_MSG_INIT(0));
REINS_PAGE_DEFINE(plain, live, &plain_title, struct reins_no_state, .open = open_page,
		  .update = update_page);
REINS_PAGE_WATCH(plain, live, temp);
#endif

#if defined(CONFIG_TEST_DUPLICATE_ACTION)
REINS_ACTION_DEFINE(lights, REINS_ACTION_PRODUCT + 1);
REINS_ACTION_DEFINE(music, REINS_ACTION_PRODUCT + 1);
#endif

static int good_handler(void)
{
	good_calls++;
	visible_in_handler = test_backend_visible();
	open_in_handler = reins_open("plain/setup", NULL, 0);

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
	if (IS_ENABLED(CONFIG_TEST_DUPLICATE_ACTION)) {
		return -EEXIST;
	}
	if (IS_ENABLED(CONFIG_TEST_APP_WITHOUT_TITLE) ||
	    IS_ENABLED(CONFIG_TEST_PAGE_WITHOUT_TITLE)) {
		return -EINVAL;
	}
	if (IS_ENABLED(CONFIG_TEST_BROKEN_OPEN) || IS_ENABLED(CONFIG_TEST_WATCH_WITHOUT_UPDATE)) {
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
 * @brief Verify that Reins notices if zbus does not call an observer.
 *
 * @details
 * Arrange:
 * - In one of the images, a page watches the channel "temp", which already has a listener.
 *   There is also a channel "temperature".
 *
 * Act:
 * - Check the observers of all channels.
 *
 * Assert:
 * - Only in this image, the listener of "temp" is reported.
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_lost_observer)
{
	zassert_equal(reins_watch_check(), IS_ENABLED(CONFIG_TEST_LOST_OBSERVER) ? 1 : 0);
}

static bool starts(void)
{
	return expected_error() == 0 && !IS_ENABLED(CONFIG_TEST_BROKEN_BACKEND);
}

/**
 * @brief Every startup handler runs once before the home page, but only without an error
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_handlers)
{
	zassert_equal(good_calls, starts() ? 1 : 0);
	zassert_equal(failing_calls, starts() ? 1 : 0);

	if (starts()) {
		zassert_str_equal(visible_in_handler, "");
	}
}

/**
 * @brief A page that a startup handler opens is on top of the home page
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_open_in_handler)
{
	if (!starts()) {
		ztest_test_skip();
	}

	zassert_ok(open_in_handler);
	zassert_str_equal(test_backend_visible(), "plain/setup");

	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_str_equal(test_backend_visible(), "plain/main");
}

/**
 * @brief Requests are refused if Reins is off
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_off)
{
	if (starts()) {
		ztest_test_skip();
	}

	zassert_equal(reins_open("plain", NULL, 0), -ENODEV);
	zassert_equal(reins_replace("plain", NULL, 0), -ENODEV);
	zassert_equal(reins_back(), -ENODEV);
	zassert_equal(reins_home(), -ENODEV);
	zassert_str_equal(test_backend_visible(), "");
}

static void *setup(void)
{
	reins_dummy_sync();

	return NULL;
}

ZTEST_SUITE(reins_startup, NULL, setup, NULL, NULL, NULL);
