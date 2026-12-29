/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

/**
 * @defgroup bridle_reins_navigation_tests Reins Navigation Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

struct yard_state {
	int visits;
};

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

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	reins_dummy_sync();
}

static void back(void)
{
	zassert_ok(reins_back());
	reins_dummy_sync();
}

static void home(void)
{
	zassert_ok(reins_home());
	reins_dummy_sync();
}

static void check_visible(const char *name)
{
	zassert_str_equal(test_backend_visible(), name);
	zassert_equal(test_backend_containers(), 1);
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

ZTEST_SUITE(reins_navigation, NULL, NULL, before, NULL, NULL);
