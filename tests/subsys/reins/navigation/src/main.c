/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>
#include <zephyr/ztest_error_hook.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

/**
 * @defgroup bridle_reins_navigation_tests Reins Navigation Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Does back lead to the default page of the app if a page was opened directly? 0 or 1 */
#define MAIN_PAGE_FIRST (IS_ENABLED(CONFIG_REINS_BACK_TO_OPENER) ? 0 : 1)

struct yard_state {
	int visits;
};

/* Usually in a header of the app */
REINS_APP_DECLARE(yard, struct yard_state);

struct page_state {
	int touched;
};

/* Two of these do not fit into the page pool. */
struct big_state {
	int touched;
	char data[196];
};

/* Name of the page that fails to open, and how often */
static const char *failing_page;
static int failures;
/* Page that opens another page from its own callback */
static const char *open_from;
static const char *open_target;
/* Action that the pages handle */
static reins_action_t handled_action;

static int last_arg;
static int last_depth;
static bool state_was_zero;

REINS_TEXT_DEFINE(yard_title, "Yard");

static bool matches(const struct reins_page_context *ctx, const char *name)
{
	return name != NULL && reins_page_find(name) == ctx->page;
}

static int page_open(struct reins_page_context *ctx)
{
	int *touched = ctx->state;
	struct yard_state *yard = ctx->app_state;

	state_was_zero = ctx->page->state_size == 0 || *touched == 0;
	if (ctx->page->state_size > 0) {
		*touched = 1;
	}
	yard->visits++;
	last_depth = ctx->depth;
	last_arg = ctx->args != NULL ? *(const int *)ctx->args : -1;

	if (failures > 0 && matches(ctx, failing_page)) {
		failures--;
		trace_add("fail:%s", ctx->page->name);
		return -EIO;
	}

	trace_add("open:%s", ctx->page->name);
	if (matches(ctx, open_from)) {
		open_from = NULL;
		zassert_ok(reins_open(open_target, NULL, 0));
	}

	return 0;
}

static bool page_action(struct reins_page_context *ctx, reins_action_t action)
{
	trace_add("action:%s:%x", ctx->page->name, action);

	return action == handled_action;
}

static void page_close(struct reins_page_context *ctx)
{
	trace_add("close:%s", ctx->page->name);
}

#define TEST_PAGE(_name, _state)                                                                   \
	REINS_PAGE_DEFINE(yard, _name, &yard_title, _state, .open = page_open,                     \
			  .action = page_action, .close = page_close)

REINS_APP_DEFINE(yard, &yard_title, "gate", struct yard_state);
TEST_PAGE(gate, struct page_state);
TEST_PAGE(a, struct page_state);
TEST_PAGE(b, struct page_state);
TEST_PAGE(c, struct page_state);
TEST_PAGE(d, struct page_state);
TEST_PAGE(e, struct page_state);
TEST_PAGE(big1, struct big_state);
TEST_PAGE(big2, struct big_state);
/* Without any optional callback */
REINS_PAGE_DEFINE(yard, plain, &yard_title, struct reins_no_state, .open = page_open);

/* An app that the home page does not belong to */
#define SHED_PAGE(_name)                                                                           \
	REINS_PAGE_DEFINE(shed, _name, &yard_title, struct page_state, .open = page_open,          \
			  .close = page_close)

REINS_APP_DEFINE(shed, &yard_title, "bench", struct yard_state);
SHED_PAGE(bench);
SHED_PAGE(tools);

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	reins_dummy_sync();
}

static void replace_page(const char *name)
{
	zassert_ok(reins_replace(name, NULL, 0));
	reins_dummy_sync();
}

static void check_visible(const char *name)
{
	zassert_str_equal(test_backend_visible(), name);
	zassert_equal(test_backend_containers(), 1);
}

static void back(void)
{
	zassert_ok(reins_back());
	reins_dummy_sync();
}

/* Go back, and check where that leads, and how many steps are left. */
static void back_to(const char *name, int depth)
{
	back();
	check_visible(name);
	zassert_equal(last_depth, depth, "%d steps left on %s", last_depth, name);
	trace_clear();
}

static void home(void)
{
	zassert_ok(reins_home());
	reins_dummy_sync();
}

#define CHECK_TRACE(_expected)                                                                     \
	do {                                                                                       \
		zassert_str_equal(trace_get(), _expected, "trace: %s", trace_get());               \
		trace_clear();                                                                     \
	} while (false)

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	failures = 0;
	test_backend_transitions(false);
	test_backend_end_transition();
	test_backend_fail_create(0);
	open_from = NULL;
	handled_action = 0;
	reins_dummy_sync();
	home();
	reins_dummy_focus_set(0);
	trace_clear();
}

/**
 * @brief The new page opens first, and then the old one closes
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_new_page_first)
{
	open_page("yard/a");
	CHECK_TRACE("open:a show:yard/a close:gate delete");
	check_visible("yard/a");

	zassert_ok(reins_replace("yard/b", NULL, 0));
	reins_dummy_sync();
	CHECK_TRACE("open:b show:yard/b close:a delete");

	back();
	CHECK_TRACE("open:gate show:yard/gate close:b delete");
	check_visible("yard/gate");
}

/**
 * @brief The old page closes first if the two do not fit into the pool
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_old_page_first)
{
	open_page("yard/big1");
	trace_clear();

	open_page("yard/big2");
	CHECK_TRACE("close:big1 delete open:big2 show:yard/big2");
	check_visible("yard/big2");

	back();
	CHECK_TRACE("close:big2 delete open:big1 show:yard/big1");
	home();
	CHECK_TRACE("open:gate show:yard/gate close:big1 delete");
}

/**
 * @brief The old page closes first if there is no memory for a second container
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_container_does_not_fit)
{
	test_backend_fail_create(1);
	open_page("yard/a");
	CHECK_TRACE("close:gate delete open:a show:yard/a");
	check_visible("yard/a");
}

/**
 * @brief Back goes through all pages, home clears the back stack
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_back_and_home)
{
	open_page("yard/a");
	open_page("yard/b");
	open_page("yard/c");
	back();
	check_visible("yard/b");
	back();
	check_visible("yard/a");
	back();
	check_visible("yard/gate");
	trace_clear();
	back();
	home();
	CHECK_TRACE("");

	open_page("yard/a");
	open_page("yard/b");
	home();
	check_visible("yard/gate");
	trace_clear();
	back();
	CHECK_TRACE("");
}

/**
 * @brief Opening the home page by its name is the same as going home
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_open_home)
{
	open_page("yard/a");
	open_page("yard");
	check_visible("yard/gate");
	trace_clear();
	back();
	CHECK_TRACE("");
}

/**
 * @brief A replaced page is not on the back stack
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_replace)
{
	open_page("yard/a");
	open_page("yard/b");
	zassert_ok(reins_replace("yard/c", NULL, 0));
	reins_dummy_sync();
	check_visible("yard/c");
	back();
	check_visible("yard/a");
}

/**
 * @brief Verify that back leads to the default page of the app if a page was opened directly.
 *
 * @details
 * Another part of the product can open a page of an app while the home page is visible. In one
 * of the images, CONFIG_REINS_BACK_TO_OPENER is enabled.
 *
 * Arrange:
 * - The home page "yard/gate" is open. It belongs to another app than "shed/tools".
 *
 * Act:
 * - Open "shed/tools" with an argument, and go back until the home page is open.
 *
 * Assert:
 * - Back leads to "shed/bench", the default page. It opens without an argument.
 * - From there, back leads to the home page.
 * - "shed/tools" is 2 steps away from the home page, and "shed/bench" 1 step.
 * - With the option, back leads to the home page at once, and "shed/tools" is 1 step away.
 *
 * @see reins_back()
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_back_opened_directly)
{
	int arg = 1;

	zassert_ok(reins_open("shed/tools", &arg, sizeof(arg)));
	reins_dummy_sync();
	zassert_equal(last_depth, 1 + MAIN_PAGE_FIRST);
	trace_clear();

	if (MAIN_PAGE_FIRST) {
		back();
		CHECK_TRACE("open:bench show:shed/bench close:tools delete");
		zassert_equal(last_arg, -1);
		zassert_equal(last_depth, 1);
	}
	back_to("yard/gate", 0);
}

/**
 * @brief Verify that back returns to the page that has opened this one, if there is one.
 *
 * @details
 * Act:
 * - Open "shed/tools" from a page of another app, and from the default page of its own app.
 *   Go back until the home page is open, both times.
 *
 * Assert:
 * - Back leads to the page that has opened "shed/tools", and then to the home page.
 *
 * @see reins_back()
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_back_opened_by_page)
{
	static const char *const openers[] = {"yard/a", "shed/bench"};

	ARRAY_FOR_EACH(openers, i) {
		open_page(openers[i]);
		open_page("shed/tools");
		zassert_equal(last_depth, 2);
		back_to(openers[i], 1);
		back_to("yard/gate", 0);
	}
}

/**
 * @brief Verify where back leads from a page that has replaced another one.
 *
 * @details
 * Act:
 * - Replace a page on top of the home page by "shed/tools", and go back.
 * - Do the same with a page that another page has opened.
 * - Replace "shed/tools" on top of the home page by "shed/bench", and go back.
 *
 * Assert:
 * - On top of the home page, "shed/tools" counts as opened directly.
 * - Otherwise back leads to the page below.
 * - "shed/bench" is the default page, so back leads to the home page.
 *
 * @see reins_replace()
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_back_after_replace)
{
	open_page("yard/a");
	replace_page("shed/tools");
	zassert_equal(last_depth, 1 + MAIN_PAGE_FIRST);
	if (MAIN_PAGE_FIRST) {
		back_to("shed/bench", 1);
	}
	back_to("yard/gate", 0);

	open_page("yard/a");
	open_page("yard/b");
	replace_page("shed/tools");
	zassert_equal(last_depth, 2);
	back_to("yard/a", 1);
	home();

	open_page("shed/tools");
	replace_page("shed/bench");
	zassert_equal(last_depth, 1);
	back_to("yard/gate", 0);
}

/**
 * @brief Verify that the home page opens if the default page of the app does not.
 *
 * @details
 * Otherwise the user could not leave the page with back.
 *
 * Arrange:
 * - "shed/tools" was opened directly, and "shed/bench" fails to open.
 *
 * Act:
 * - Go back.
 * - Do the same while there is no memory for two pages.
 *
 * Assert:
 * - The home page is open both times. The page that was visible closes, also if it had to open
 *   again in between.
 *
 * @see reins_back()
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_back_default_page_fails)
{
	if (!MAIN_PAGE_FIRST) {
		ztest_test_skip();
	}

	open_page("shed/tools");
	failing_page = "shed/bench";
	failures = 1;
	trace_clear();
	back();
	CHECK_TRACE("fail:bench delete open:gate show:yard/gate close:tools delete");
	check_visible("yard/gate");

	open_page("shed/tools");
	failures = 1;
	test_backend_fail_create(1);
	trace_clear();
	back();
	CHECK_TRACE("close:tools delete fail:bench delete open:tools show:shed/tools "
		    "open:gate show:yard/gate close:tools delete");
	check_visible("yard/gate");
}

/**
 * @brief Verify where back leads if the back stack has dropped the page that opened another one.
 *
 * @details
 * Three pages fit on the back stack of this test.
 *
 * Act:
 * - Open "yard/a", from there "shed/tools", and three more pages. The last one drops "yard/a".
 *   Go back until the home page is open.
 * - Open "shed/tools" directly, and four more pages. The last one drops "shed/tools". Go back
 *   until the home page is open.
 *
 * Assert:
 * - "shed/tools" now counts as opened directly, so "shed/bench" comes after it.
 * - If "shed/tools" itself is dropped, "shed/bench" does not open.
 * - Each page knows the right number of steps.
 *
 * @see reins_page_context::depth
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_back_opener_dropped)
{
	open_page("yard/a");
	open_page("shed/tools");
	open_page("yard/b");
	open_page("yard/c");
	zassert_equal(last_depth, 4);
	open_page("yard/d");
	zassert_equal(last_depth, 4 + MAIN_PAGE_FIRST);
	back_to("yard/c", 3 + MAIN_PAGE_FIRST);
	back_to("yard/b", 2 + MAIN_PAGE_FIRST);
	back_to("shed/tools", 1 + MAIN_PAGE_FIRST);
	if (MAIN_PAGE_FIRST) {
		back_to("shed/bench", 1);
	}
	back_to("yard/gate", 0);

	open_page("shed/tools");
	open_page("yard/a");
	open_page("yard/b");
	open_page("yard/c");
	zassert_equal(last_depth, 4 + MAIN_PAGE_FIRST);
	open_page("yard/d");
	zassert_equal(last_depth, 4);
	back_to("yard/c", 3);
	back_to("yard/b", 2);
	back_to("yard/a", 1);
	back_to("yard/gate", 0);
}

/**
 * @brief A full back stack drops the oldest page, but never the home page
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_full_back_stack)
{
	static const char *const expected[] = {"yard/d", "yard/c", "yard/b", "yard/gate"};

	open_page("yard/a");
	open_page("yard/b");
	open_page("yard/c");
	open_page("yard/d");
	open_page("yard/e");

	ARRAY_FOR_EACH(expected, i) {
		back();
		check_visible(expected[i]);
	}
}

/**
 * @brief Verify that a page knows how many steps it is away from the home page.
 *
 * @details
 * The layouts decide with this number whether a page needs a button that leads back. Three
 * pages fit on the back stack of this test.
 *
 * Arrange:
 * - The home page "yard/gate" is open.
 *
 * Act:
 * - Open five other pages, one after the other.
 * - Go back until the home page is open.
 * - Replace the home page, and then the page that has replaced it.
 * - Open a page, and let the next one fail to open while the old one is already closed.
 * - Open the home page with an argument, which makes it a normal page.
 *
 * Assert:
 * - With each opened page the number grows by one. It stays at 4 when the back stack is full.
 * - On the way back it counts down to 1, and is 0 on the home page.
 * - It is 1 for a page that has replaced the home page or a page next to it.
 * - The page that opens again after the failure has the same number as before.
 * - It is 1 for the home page with an argument.
 *
 * @see reins_page_context::depth
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_depth)
{
	static const char *const names[] = {"yard/a", "yard/b", "yard/c", "yard/d", "yard/e"};
	static const int forward[] = {1, 2, 3, 4, 4};
	static const int backward[] = {3, 2, 1, 0};
	int arg = 1;

	ARRAY_FOR_EACH(names, i) {
		open_page(names[i]);
		zassert_equal(last_depth, forward[i], "%d for %s", last_depth, names[i]);
	}
	ARRAY_FOR_EACH(backward, i) {
		back();
		zassert_equal(last_depth, backward[i], "%d after %d steps", last_depth, (int)i + 1);
	}
	check_visible("yard/gate");
	/* This test does not need the trace, but it would get too long. */
	trace_clear();

	zassert_ok(reins_replace("yard/a", NULL, 0));
	reins_dummy_sync();
	zassert_equal(last_depth, 1);
	zassert_ok(reins_replace("yard/b", NULL, 0));
	reins_dummy_sync();
	zassert_equal(last_depth, 1);

	open_page("yard/big1");
	zassert_equal(last_depth, 2);
	failing_page = "yard/big2";
	failures = 1;
	open_page("yard/big2");
	check_visible("yard/big1");
	zassert_equal(last_depth, 2);

	home();
	zassert_equal(last_depth, 0);
	zassert_ok(reins_open("yard", &arg, sizeof(arg)));
	reins_dummy_sync();
	zassert_equal(last_depth, 1);
}

/**
 * @brief The same page opens again only with other arguments
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_arguments)
{
	int arg = 1;

	zassert_ok(reins_open("yard/a", &arg, sizeof(arg)));
	arg = 99; /* the arguments are copied */
	reins_dummy_sync();
	zassert_equal(last_arg, 1);
	trace_clear();

	arg = 1;
	zassert_ok(reins_open("yard/a", &arg, sizeof(arg)));
	reins_dummy_sync();
	CHECK_TRACE("");

	arg = 2;
	zassert_ok(reins_open("yard/a", &arg, sizeof(arg)));
	reins_dummy_sync();
	zassert_equal(last_arg, 2);
	CHECK_TRACE("open:a show:yard/a close:a delete");

	back();
	zassert_equal(last_arg, 1);

	/* Home with arguments is an ordinary page. */
	zassert_ok(reins_open("yard/gate", &arg, sizeof(arg)));
	reins_dummy_sync();
	zassert_equal(last_arg, 2);
	back();
	check_visible("yard/a");
}

/**
 * @brief Errors that the caller gets at once
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_errors)
{
	static const uint8_t args[CONFIG_REINS_ARGS_SIZE + 1];

	zassert_equal(reins_open("cellar", NULL, 0), -ENOENT);
	zassert_equal(reins_open("yard/cellar", NULL, 0), -ENOENT);
	zassert_equal(reins_replace(NULL, NULL, 0), -ENOENT);
	zassert_equal(reins_open("yard/a", NULL, 1), -EINVAL);
	zassert_equal(reins_open("yard/a", args, sizeof(args)), -EMSGSIZE);
	reins_dummy_sync();
	CHECK_TRACE("");

	zassert_ok(reins_open("yard/a", args, sizeof(args) - 1));
	reins_dummy_sync();
	check_visible("yard/a");
}

/**
 * @brief The last request wins
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_last_request_wins)
{
	zassert_ok(reins_open("yard/a", NULL, 0));
	zassert_ok(reins_open("yard/b", NULL, 0));
	CHECK_TRACE("");
	reins_dummy_sync();
	CHECK_TRACE("open:b show:yard/b close:gate delete");
}

/**
 * @brief Verify that a page change waits while another thread uses the toolkit.
 *
 * @details
 * The backend of this test has a lock, like the one for LVGL. It also checks before each
 * call that Reins holds the lock, so all other tests check that, too.
 *
 * Arrange:
 * - The home page "yard/gate" is open.
 * - The thread of the test takes the lock.
 *
 * Act:
 * - Open "yard/a", give the UI thread time to work, and open "yard/b".
 * - Release the lock.
 *
 * Assert:
 * - Nothing happens until the lock is released.
 * - Then only "yard/b" opens, because the last request wins.
 *
 * @see reins_backend::lock
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_lock)
{
	reins_backend.lock();
	zassert_ok(reins_open("yard/a", NULL, 0));
	k_sleep(K_MSEC(20));
	zassert_ok(reins_open("yard/b", NULL, 0));
	k_sleep(K_MSEC(20));
	CHECK_TRACE("");
	reins_backend.unlock();

	reins_dummy_sync();
	CHECK_TRACE("open:b show:yard/b close:gate delete");
}

/**
 * @brief A page can open another page from its own callback
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_open_in_callback)
{
	open_from = "yard/a";
	open_target = "yard/b";
	open_page("yard/a");
	CHECK_TRACE("open:a show:yard/a close:gate delete "
		    "open:b show:yard/b close:a delete");
	back();
	check_visible("yard/a");
}

/**
 * @brief The page state is zeroed on open, the app state survives
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_state)
{
	const struct yard_state *yard = reins_page_find("yard")->app->state;
	int visits = yard->visits;

	for (int i = 0; i < 3; i++) {
		open_page("yard/a");
		zassert_true(state_was_zero);
		open_page("yard/b");
		zassert_true(state_was_zero);
	}
	zassert_equal(yard->visits, visits + 6);
}

/**
 * @brief The focus is restored after going back and home, but not on a new page
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_focus)
{
	reins_dummy_focus_set(3);
	open_page("yard/a");
	zassert_equal(reins_dummy_focus_get(), 0);
	reins_dummy_focus_set(5);
	open_page("yard/b");
	back();
	zassert_equal(reins_dummy_focus_get(), 5);
	back();
	zassert_equal(reins_dummy_focus_get(), 3);

	open_page("yard/a");
	open_page("yard/b");
	home();
	zassert_equal(reins_dummy_focus_get(), 3);
}

/**
 * @brief The page is asked first, but never about home
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_actions)
{
	open_page("yard/a");
	open_page("yard/b");
	trace_clear();

	handled_action = REINS_ACTION_BACK;
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	CHECK_TRACE("action:b:4");
	check_visible("yard/b");

	handled_action = 0;
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	check_visible("yard/a");
	trace_clear();

	zassert_false(reins_dummy_action(REINS_ACTION_NEXT));
	zassert_false(reins_dummy_action(REINS_ACTION_PRODUCT));
	CHECK_TRACE("action:a:2 action:a:1000");

	handled_action = REINS_ACTION_HOME;
	zassert_true(reins_dummy_action(REINS_ACTION_HOME));
	CHECK_TRACE("open:gate show:yard/gate close:a delete");
}

/**
 * @brief Only the open callback is mandatory
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_optional_callbacks)
{
	open_page("yard/plain");
	check_visible("yard/plain");
	zassert_false(reins_dummy_action(REINS_ACTION_SELECT));
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	check_visible("yard/gate");
}

/**
 * @brief If a page fails to open, the old one stays, and so does the back stack
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_open_fails)
{
	open_page("yard/a");
	trace_clear();

	failing_page = "yard/b";
	failures = 1;
	open_page("yard/b");
	CHECK_TRACE("fail:b delete");
	check_visible("yard/a");

	/* The same when going back */
	open_page("yard/c");
	failing_page = "yard/a";
	failures = 1;
	back();
	check_visible("yard/c");
	back();
	check_visible("yard/a");
	back();
	check_visible("yard/gate");
}

/**
 * @brief If the old page is already closed, it opens again
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_open_fails_old_page_closed)
{
	int arg = 7;

	zassert_ok(reins_open("yard/big1", &arg, sizeof(arg)));
	reins_dummy_sync();
	reins_dummy_focus_set(2);
	trace_clear();

	failing_page = "yard/big2";
	failures = 1;
	open_page("yard/big2");
	CHECK_TRACE("close:big1 delete fail:big2 delete "
		    "open:big1 show:yard/big1");
	check_visible("yard/big1");
	zassert_equal(last_arg, 7);
	zassert_equal(reins_dummy_focus_get(), 2);
}

/**
 * @brief If the old page does not open again either, the home page opens
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_open_fails_twice)
{
	open_page("yard/a");
	open_page("yard/big1");
	trace_clear();

	/* No container for the new page, and none for the old one */
	test_backend_fail_create(3);
	open_page("yard/b");
	CHECK_TRACE("close:big1 delete open:gate show:yard/gate");
	check_visible("yard/gate");

	/* The back stack is empty */
	back();
	CHECK_TRACE("");
}

/**
 * @brief Verify the order of a page change that takes time.
 *
 * @details
 * Arrange:
 * - Each page change has a transition that lasts until the test ends it.
 *
 * Act:
 * - Open "yard/a", replace it by "yard/b", open "shed/bench", go back, open the home page by its
 *   name, open "yard/a", and go home. End the transition after each step.
 *
 * Assert:
 * - The new page opens first. The old one closes at the end of the transition, not earlier.
 * - In between, both containers exist, and the backend still shows the old page.
 * - Open and replace go forward, back and home go backward.
 *
 * @see reins_backend::transition_start
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_transition)
{
	static const struct {
		enum {
			OPEN,
			REPLACE,
			BACK,
			HOME,
		} step;
		const char *page;
		const char *start;
		const char *end;
	} cases[] = {
		{OPEN, "yard/a", "open:a forward", "show:yard/a close:gate delete"},
		{REPLACE, "yard/b", "open:b forward", "show:yard/b close:a delete"},
		{OPEN, "shed/bench", "open:bench forward", "show:shed/bench close:b delete"},
		{BACK, "yard/b", "open:b backward", "show:yard/b close:bench delete"},
		{OPEN, "yard", "open:gate backward", "show:yard/gate close:b delete"},
		{OPEN, "yard/a", "open:a forward", "show:yard/a close:gate delete"},
		{HOME, "yard/gate", "open:gate backward", "show:yard/gate close:a delete"},
	};
	const char *old = "yard/gate";

	test_backend_transitions(true);
	ARRAY_FOR_EACH_PTR(cases, c) {
		switch (c->step) {
		case OPEN:
			open_page(c->page);
			break;
		case REPLACE:
			replace_page(c->page);
			break;
		case BACK:
			back();
			break;
		default:
			home();
			break;
		}
		CHECK_TRACE(c->start);
		zassert_equal(test_backend_containers(), 2);
		zassert_str_equal(test_backend_visible(), old);

		test_backend_end_transition();
		CHECK_TRACE(c->end);
		zassert_equal(test_backend_containers(), 1);
		old = test_backend_visible();
	}
	check_visible("yard/gate");
}

/**
 * @brief Verify that requests wait for the end of a transition, and that the last one wins.
 *
 * @details
 * Act:
 * - Open "yard/a". During the transition, open "yard/b" and then "yard/c".
 * - End the transition, end the one that follows, and go back.
 * - Open "yard/b". During the transition, go home.
 *
 * Assert:
 * - Nothing happens until the first transition is over and "yard/gate" is closed.
 * - Then "yard/c" opens, also with a transition. "yard/b" never opens.
 * - "yard/a" is below it on the back stack, although the user has seen it only for a moment.
 * - Home also waits.
 *
 * @see reins_open()
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_transition_requests)
{
	test_backend_transitions(true);
	open_page("yard/a");
	trace_clear();
	open_page("yard/b");
	open_page("yard/c");
	CHECK_TRACE("");

	test_backend_end_transition();
	CHECK_TRACE("show:yard/a close:gate delete open:c forward");
	test_backend_end_transition();
	CHECK_TRACE("show:yard/c close:a delete");
	back();
	test_backend_end_transition();
	check_visible("yard/a");
	trace_clear();

	open_page("yard/b");
	home();
	CHECK_TRACE("open:b forward");
	test_backend_end_transition();
	CHECK_TRACE("show:yard/b close:a delete open:gate backward");
	test_backend_end_transition();
	check_visible("yard/gate");
}

/**
 * @brief Verify that a page that fails to open has no transition.
 *
 * @details
 * Act:
 * - Open "yard/a". During the transition, open "yard/b", which fails.
 * - Go home, and open "shed/tools" directly. Go back while "shed/bench" fails.
 *
 * Assert:
 * - After the transition, "yard/a" stays open. The next page change works.
 * - The home page opens at once instead of "shed/bench", because there was an error.
 *
 * @see reins_page::open
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_transition_open_fails)
{
	test_backend_transitions(true);
	open_page("yard/a");
	failing_page = "yard/b";
	failures = 1;
	open_page("yard/b");
	trace_clear();
	test_backend_end_transition();
	CHECK_TRACE("show:yard/a close:gate delete fail:b delete");
	check_visible("yard/a");

	home();
	test_backend_end_transition();
	if (!MAIN_PAGE_FIRST) {
		return;
	}
	open_page("shed/tools");
	test_backend_end_transition();
	trace_clear();
	failing_page = "shed/bench";
	failures = 1;
	back();
	CHECK_TRACE("fail:bench delete open:gate show:yard/gate close:tools delete");
	check_visible("yard/gate");
}

/**
 * @brief Verify that there is no transition if there is not enough memory for two pages.
 *
 * @details
 * Act:
 * - Open "yard/big1" and then "yard/big2". They do not fit into the page pool together.
 * - Open "yard/a" while there is no memory for a second container.
 * - Open "yard/big1" and then "yard/big2", which fails.
 *
 * Assert:
 * - Each time, the old page closes first, and the new one is visible at once.
 * - "yard/big1" opens again without a transition.
 *
 * @see CONFIG_REINS_PAGE_POOL_SIZE
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_transition_no_memory)
{
	test_backend_transitions(true);
	open_page("yard/big1");
	test_backend_end_transition();
	trace_clear();
	open_page("yard/big2");
	CHECK_TRACE("close:big1 delete open:big2 show:yard/big2");

	test_backend_fail_create(1);
	open_page("yard/a");
	CHECK_TRACE("close:big2 delete open:a show:yard/a");

	open_page("yard/big1");
	test_backend_end_transition();
	trace_clear();
	failing_page = "yard/big2";
	failures = 1;
	open_page("yard/big2");
	CHECK_TRACE("close:big1 delete fail:big2 delete open:big1 show:yard/big1");
	check_visible("yard/big1");
}

/**
 * @brief Verify that only the end of its own transition ends a page change.
 *
 * @details
 * Act:
 * - Report the end of a transition twice while there is none. Then open "yard/a".
 *
 * Assert:
 * - The page change waits for its own end.
 *
 * @see reins_backend_transition_done()
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_transition_wrong_end)
{
	test_backend_end_transition();
	test_backend_end_transition();
	CHECK_TRACE("");

	test_backend_transitions(true);
	open_page("yard/a");
	reins_dummy_sync();
	CHECK_TRACE("open:a forward");
	test_backend_end_transition();
	check_visible("yard/a");
}

#define THREADS 4
#define ROUNDS  50

static K_THREAD_STACK_ARRAY_DEFINE(thread_stacks, THREADS, 1024);
static struct k_thread threads[THREADS];

static void request_thread(void *number, void *p2, void *p3)
{
	static const char *const targets[] = {"yard/a", "yard/b", "yard/big1", "yard/big2"};
	int n = POINTER_TO_INT(number);

	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	for (int i = 0; i < ROUNDS; i++) {
		int arg = i;

		switch ((i + n) % 4) {
		case 0:
			(void)reins_back();
			break;
		case 1:
			(void)reins_replace(targets[n], &arg, sizeof(arg));
			break;
		default:
			(void)reins_open(targets[n], &arg, sizeof(arg));
			break;
		}
		trace_clear();
		k_sleep(K_USEC(100 * (n + 1)));
	}
}

/**
 * @brief Requests from several threads at the same time
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_threads)
{
	for (int i = 0; i < THREADS; i++) {
		k_thread_create(&threads[i], thread_stacks[i],
				K_THREAD_STACK_SIZEOF(thread_stacks[i]), request_thread,
				INT_TO_POINTER(i), NULL, NULL, 6 + i % 2, 0, K_NO_WAIT);
	}
	for (int i = 0; i < THREADS; i++) {
		zassert_ok(k_thread_join(&threads[i], K_SECONDS(10)));
	}
	reins_dummy_sync();
	zassert_equal(test_backend_containers(), 1);

	open_page("yard/c");
	check_visible("yard/c");
	home();
	check_visible("yard/gate");
}

/**
 * @brief Verify that a page gets the state of its app with the right type.
 *
 * @details
 * Arrange:
 * - The type of the app state is declared.
 *
 * Act:
 * - Get the app state for a page of this app.
 *
 * Assert:
 * - It is the state of the app, and a pointer to the declared type.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_app_state)
{
	const struct reins_page *page = reins_page_find("yard/a");
	const struct reins_page_context context = {.page = page, .app_state = page->app->state};
	const struct reins_page_context *ctx = &context;

	/* A void pointer would hide a wrong type. */
	BUILD_ASSERT(__builtin_types_compatible_p(__typeof__(REINS_APP_STATE(yard, ctx)),
						  struct yard_state *));
	zassert_equal_ptr(REINS_APP_STATE(yard, ctx), page->app->state);
}

/**
 * @brief Verify that a page cannot take the state of another app.
 *
 * @details
 * Arrange:
 * - The page belongs to the app shed.
 *
 * Act:
 * - Ask for the state of the app yard.
 *
 * Assert:
 * - An assertion fails, which ends the test. If not, the test itself reports the error.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_navigation, test_app_state_of_another_app)
{
	const struct reins_page *page = reins_page_find("shed/tools");
	const struct reins_page_context ctx = {.page = page, .app_state = page->app->state};
	const struct yard_state *yard;

	ztest_set_assert_valid(true);
	yard = REINS_APP_STATE(yard, &ctx);
	ztest_set_assert_valid(false);
	zassert_unreachable("Got %p, the state of another app", yard);
}

ZTEST_SUITE(reins_navigation, NULL, NULL, before, NULL, NULL);
