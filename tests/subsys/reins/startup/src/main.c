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
static bool locked_in_handler;

/* What the init callback of the app has seen */
static struct {
	int calls;
	int handler_calls;
	int start;
	const char *visible;
	bool locked;
	const void *state;
} in_init;
static int start_in_open;

REINS_TEXT_DEFINE(plain_title, "Plain");

struct plain {
	int start;
};

static void init_plain(void *state)
{
	struct plain *plain = state;

	in_init.calls++;
	in_init.handler_calls = good_calls + failing_calls;
	in_init.start = plain->start;
	in_init.visible = test_backend_visible();
	in_init.locked = test_backend_is_locked();
	in_init.state = state;
	plain->start = 7;
}

static int open_page(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

static int open_main(struct reins_page_context *ctx)
{
	const struct plain *plain = ctx->app_state;

	start_in_open = plain->start;

	return 0;
}

REINS_APP_DEFINE(plain, &plain_title, "main", struct plain, .init = init_plain);
REINS_PAGE_DEFINE(plain, main, &plain_title, struct reins_no_state, .open = open_main);
REINS_PAGE_DEFINE(plain, setup, &plain_title, struct reins_no_state, .open = open_page);

#if defined(CONFIG_TEST_BROKEN_ENTRIES)
struct level {
	int value;
};

/*
 * Each entry has a single mistake, and there is one for each kind. Two more are in Kconfig:
 * the app garage expects that the product brings the pages garage/cellar and garage/light, which
 * nobody does.
 */
REINS_APP_DEFINE(no_default, &plain_title, "missing", struct reins_no_state);
REINS_PAGE_DEFINE(no_default, main, &plain_title, struct reins_no_state, .open = open_page);

REINS_APP_DEFINE(no_title, NULL, "main", struct reins_no_state);
REINS_PAGE_DEFINE(no_title, main, &plain_title, struct reins_no_state, .open = open_page);

REINS_PAGE_DEFINE(plain, no_open, &plain_title, struct reins_no_state);
REINS_PAGE_DEFINE(plain, no_title, NULL, struct reins_no_state, .open = open_page);

ZBUS_CHAN_DEFINE(water, struct level, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));
REINS_PAGE_WATCH(plain, main, water);

REINS_ACTION_DEFINE(lights, REINS_ACTION_PRODUCT + 1);
REINS_ACTION_DEFINE(music, REINS_ACTION_PRODUCT + 1);

/* A format conversion that the English text does not have */
REINS_LANGUAGE_DEFINE(de, "Deutsch");
REINS_TRANSLATION_DEFINE(de, plain_title, "Einfach %s");

/* The same for texts with a number: a wrong form in English and in German, */
REINS_TEXT_PLURAL_DEFINE(plain_minutes, "%s minute", "%d minutes");
REINS_TEXT_PLURAL_DEFINE(plain_hours, "One hour", "%d hours");
REINS_TRANSLATION_PLURAL_DEFINE(de, plain_hours, .one = "%s Stunde", .other = "%d Stunden");
/* a form "other" without the number, and none at all */
REINS_TEXT_PLURAL_DEFINE(plain_days, "%d day", "%d days");
REINS_TRANSLATION_PLURAL_DEFINE(de, plain_days, .one = "Ein Tag", .other = "Tage");
REINS_TEXT_PLURAL_DEFINE(plain_weeks, "%d week", "%d weeks");
REINS_TRANSLATION_PLURAL_DEFINE(de, plain_weeks, .one = "%d Woche");

#define BROKEN_ENTRIES 13
#else
#define BROKEN_ENTRIES 0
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

static int good_handler(void)
{
	good_calls++;
	visible_in_handler = test_backend_visible();
	locked_in_handler = test_backend_is_locked();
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

/* The broken entries, and the home page and the default language if they do not exist */
static int expected_errors(void)
{
	int errors = BROKEN_ENTRIES + (reins_page_find(CONFIG_REINS_HOME) == NULL ? 1 : 0);

	errors += reins_language_find(CONFIG_REINS_LANGUAGE_DEFAULT) == NULL ? 1 : 0;

	return errors;
}

/**
 * @brief Verify that the check finds every mistake in the configuration.
 *
 * @details
 * Arrange:
 * - One image has an entry for each kind of mistake: a missing default page, an app and a page
 *   without a title, a page without an open callback, a page that watches a channel without an
 *   update callback, two actions with the same code, wrong forms of texts with a number, and
 *   two pages that the product has to bring, but does not. Its home page and its default
 *   language do not exist either.
 * - In another image, the only mistake is that no home page is set.
 *
 * Act:
 * - Check the configuration.
 *
 * Assert:
 * - Each mistake counts once, and the entries without a mistake do not count.
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_check)
{
	zassert_equal(reins_registry_check(), expected_errors());
}

/**
 * @brief The check finds a wrong English form of a text with a number in every image
 *
 * An image with English only has no translations to check, but the English forms can still differ.
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_check_plural)
{
	static const struct reins_text_plural good = {
		.id = "good",
		.one = "One minute",
		.other = "%d minutes",
	};
	static const struct reins_text_plural bad = {
		.id = "bad",
		.one = "%s minute",
		.other = "%d minutes",
	};
	static const struct reins_text_plural no_other = {
		.id = "no_other",
		.one = "%d minute",
	};

	zassert_equal(reins_text_plural_check(&good), 0);
	zassert_equal(reins_text_plural_check(&bad), 1);
	zassert_equal(reins_text_plural_check(&no_other), 1);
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
	return expected_errors() == 0 && !IS_ENABLED(CONFIG_TEST_BROKEN_BACKEND);
}

/**
 * @brief Every startup handler runs once before the home page, but only without an error
 *
 * Reins does not lock the toolkit meanwhile, because a handler can take long.
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_handlers)
{
	zassert_equal(good_calls, starts() ? 1 : 0);
	zassert_equal(failing_calls, starts() ? 1 : 0);

	if (starts()) {
		zassert_str_equal(visible_in_handler, "");
		zassert_false(locked_in_handler);
	}
}

/**
 * @brief Verify that an app sets the start values of its state before any page opens.
 *
 * @details
 * Arrange:
 * - The app of the home page has an init callback, which changes the app state.
 *
 * Act:
 * - Start Reins.
 *
 * Assert:
 * - The callback runs once, but not at all if Reins does not start.
 * - It gets the zeroed app state, and it holds the lock of the toolkit.
 * - It runs after the startup handlers, and no page is visible yet.
 * - The home page sees the new value when it opens.
 *
 * @ingroup bridle_reins_startup_tests
 */
ZTEST(reins_startup, test_app_init)
{
	zassert_equal(in_init.calls, starts() ? 1 : 0);

	if (starts()) {
		zassert_equal_ptr(in_init.state, reins_page_find("plain")->app->state);
		zassert_equal(in_init.start, 0);
		zassert_true(in_init.locked);
		zassert_equal(in_init.handler_calls, 2);
		zassert_str_equal(in_init.visible, "");
		zassert_equal(start_in_open, 7);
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
