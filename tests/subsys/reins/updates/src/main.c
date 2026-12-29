/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

/**
 * @defgroup bridle_reins_updates_tests Reins Updates Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than Reins waits until it tries to read a busy channel again */
#define AFTER_RETRY K_MSEC(50)

struct level {
	int value;
};

ZBUS_CHAN_DEFINE(water, struct level, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));
ZBUS_CHAN_DEFINE(food, struct level, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));
/* Nobody publishes on this one. */
ZBUS_CHAN_DEFINE(honey, struct level, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(7));

/*
 * Test app. Every page notes in the trace what Reins does with it.
 */

struct small_state {
	int updates;
};

/* Two of these do not fit into the page pool. */
struct large_state {
	int updates;
	char data[196];
};

/* The next open of this page fails, and publishes a value before that. */
static const char *failing_page;
static int published_in_open;
/* Published on the channel "water" right after the page has read it */
static int published_in_update;
/* The next update takes a while after it has read the value. */
static bool slow_update;
/* What update returns instead of reading the channel, or 0 */
static int update_error;
/* While this is set, open waits for it. */
static struct k_sem *open_waits;
static int last_arg;

REINS_TEXT_DEFINE(yard_title, "Yard");

static void publish(const struct zbus_channel *channel, int value)
{
	const struct level level = {.value = value};

	zassert_ok(zbus_chan_pub(channel, &level, K_NO_WAIT));
}

static int page_open(struct reins_page_context *ctx)
{
	last_arg = ctx->args != NULL ? *(const int *)ctx->args : 0;
	if (published_in_open != 0) {
		publish(&water, published_in_open);
		published_in_open = 0;
	}
	if (open_waits != NULL) {
		k_sem_take(open_waits, K_FOREVER);
	}
	if (failing_page != NULL && reins_page_find(failing_page) == ctx->page) {
		failing_page = NULL;
		trace_add("fail:%s", ctx->page->name);
		return -EIO;
	}
	trace_add("open:%s", ctx->page->name);

	return 0;
}

static int page_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	const char *name = channel == &water ? "water" : channel == &food ? "food" : "honey";
	int *updates = ctx->state;
	struct level level;
	int ret = update_error;

	zassert_true(test_backend_is_locked(), "Reins has not locked the toolkit");
	if (ret == 0) {
		ret = zbus_chan_read(channel, &level, K_NO_WAIT);
	}
	if (ret != 0) {
		trace_add("update:%s:%s:error", ctx->page->name, name);
		return ret;
	}
	(*updates)++;
	if (published_in_update != 0) {
		int value = published_in_update;

		published_in_update = 0;
		publish(&water, value);
	}
	if (slow_update) {
		slow_update = false;
		k_sleep(K_MSEC(10));
	}
	trace_add("update:%s:%s:%d", ctx->page->name, name, level.value);

	return 0;
}

static void page_close(struct reins_page_context *ctx)
{
	trace_add("close:%s", ctx->page->name);
}

#define TEST_PAGE(_name, _state)                                                                   \
	REINS_PAGE_DEFINE(yard, _name, &yard_title, _state, .open = page_open,                     \
			  .update = page_update, .close = page_close)

REINS_APP_DEFINE(yard, &yard_title, "gate", struct reins_no_state);
/* Does not watch anything, and has no update */
REINS_PAGE_DEFINE(yard, gate, &yard_title, struct reins_no_state, .open = page_open,
		  .close = page_close);
TEST_PAGE(barn, struct small_state);
TEST_PAGE(stable, struct small_state);
TEST_PAGE(garden, struct small_state);
TEST_PAGE(meadow, struct large_state);
TEST_PAGE(forest, struct large_state);

REINS_PAGE_WATCH(yard, barn, water);
REINS_PAGE_WATCH(yard, stable, water);
REINS_PAGE_WATCH(yard, stable, food);
REINS_PAGE_WATCH(yard, garden, honey);
REINS_PAGE_WATCH(yard, meadow, water);
REINS_PAGE_WATCH(yard, forest, water);

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	reins_dummy_sync();
}

#define CHECK_TRACE(_expected)                                                                     \
	do {                                                                                       \
		zassert_str_equal(trace_get(), _expected, "trace: %s", trace_get());               \
		trace_clear();                                                                     \
	} while (false)

/*
 * The trace starts like this, and after that the page only finds a busy channel. The number of
 * tries depends on what else the UI thread does.
 */
static void check_busy_trace(const char *start)
{
	const char *rest = trace_get() + strlen(start);

	zassert_ok(strncmp(trace_get(), start, strlen(start)), "trace: %s", trace_get());
	while (*rest != '\0') {
		static const char retry[] = " update:barn:water:error";

		zassert_ok(strncmp(rest, retry, strlen(retry)), "trace: %s", trace_get());
		rest += strlen(retry);
	}
	trace_clear();
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	failing_page = NULL;
	published_in_open = 0;
	published_in_update = 0;
	slow_update = false;
	update_error = 0;
	open_waits = NULL;
	test_backend_transitions(false);
	test_backend_end_transition();
	zassert_ok(reins_home());
	reins_dummy_sync();
	publish(&water, 0);
	publish(&food, 0);
	reins_dummy_sync();
	trace_clear();
}

/**
 * @brief Verify what a page gets if nobody has published a value yet.
 *
 * @details
 * Arrange:
 * - The channel "honey" still has its initial value 7.
 *
 * Act:
 * - Open "yard/garden", which watches this channel.
 *
 * Assert:
 * - Reins calls update once, and the page reads the initial value.
 *
 * @see REINS_PAGE_WATCH()
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_no_value_yet)
{
	open_page("yard/garden");
	CHECK_TRACE("open:garden update:garden:honey:7 show:yard/garden close:gate delete");
}

/**
 * @brief Verify that a page has its values before it is visible, and then gets each new one.
 *
 * @details
 * Arrange:
 * - Both channels have a value, and "yard/gate" is open, which watches none of them.
 *
 * Act:
 * - Open "yard/stable", which watches both channels, and publish a new value on one.
 *
 * Assert:
 * - Update is called once for each channel, after open and before the page is visible.
 * - After that, it is only called for the channel that has changed.
 *
 * @see reins_page::update
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_open_and_change)
{
	publish(&water, 1);
	publish(&food, 2);
	open_page("yard/stable");
	/* The order of the channels is not fixed. */
	zassert_true(strcmp(trace_get(), "open:stable update:stable:food:2 update:stable:water:1 "
					 "show:yard/stable close:gate delete") == 0 ||
			     strcmp(trace_get(),
				    "open:stable update:stable:water:1 update:stable:food:2 "
				    "show:yard/stable close:gate delete") == 0,
		     "trace: %s", trace_get());
	trace_clear();

	publish(&food, 3);
	reins_dummy_sync();
	CHECK_TRACE("update:stable:food:3");
}

/**
 * @brief Verify that several changes lead to a single update with the latest value.
 *
 * @details
 * Arrange:
 * - "yard/barn" is open.
 *
 * Act:
 * - Publish three values while the UI thread cannot run.
 *
 * Assert:
 * - Update is called once, and the page reads the third value.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_latest_value)
{
	open_page("yard/barn");
	trace_clear();

	k_sched_lock();
	publish(&water, 1);
	publish(&water, 2);
	publish(&water, 3);
	k_sched_unlock();
	reins_dummy_sync();
	CHECK_TRACE("update:barn:water:3");
}

/**
 * @brief Verify that a value is not lost if it comes while the page shows the one before.
 *
 * @details
 * This is the moment in which a mark could be cleared by mistake. The page publishes the value
 * itself, so that it comes exactly then, as if a sender had interrupted the UI thread.
 *
 * Arrange:
 * - "yard/gate" is open.
 *
 * Act:
 * - Open "yard/barn", and publish a value during its first update.
 * - Publish a value, and another one during the update that follows.
 *
 * Assert:
 * - Each time, the page gets one more update with the later value.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_change_during_update)
{
	published_in_update = 1;
	open_page("yard/barn");
	CHECK_TRACE("open:barn update:barn:water:0 show:yard/barn close:gate delete "
		    "update:barn:water:1");

	published_in_update = 3;
	publish(&water, 2);
	reins_dummy_sync();
	CHECK_TRACE("update:barn:water:2 update:barn:water:3");
}

static void isr_publish(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	publish(&water, 5);
}

static K_TIMER_DEFINE(isr_timer, isr_publish, NULL);

/**
 * @brief Verify that an interrupt can publish a value on a watched channel.
 *
 * @details
 * Arrange:
 * - "yard/barn" is open.
 *
 * Act:
 * - Publish a value in the handler of a timer, which runs in an interrupt.
 *
 * Assert:
 * - Update is called once, on the UI thread, and the page reads the value.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_interrupt)
{
	open_page("yard/barn");
	trace_clear();

	k_timer_start(&isr_timer, K_MSEC(1), K_NO_WAIT);
	k_timer_status_sync(&isr_timer);
	reins_dummy_sync();
	CHECK_TRACE("update:barn:water:5");
}

/**
 * @brief Verify that a value is not lost while the test waits in reins_dummy_sync().
 *
 * @details
 * While a work queue is drained, it refuses work of others. So nobody would tell the page
 * about a value that comes at that time.
 *
 * Arrange:
 * - "yard/barn" is open, and its next update takes 10 ms.
 *
 * Act:
 * - Publish a value and wait with reins_dummy_sync(). An interrupt publishes another one in
 *   the meantime, after the page has read the first one.
 *
 * Assert:
 * - The page gets both values.
 *
 * @see reins_dummy_sync()
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_change_during_sync)
{
	open_page("yard/barn");
	k_sleep(AFTER_RETRY);
	trace_clear();

	slow_update = true;
	publish(&water, 1);
	k_timer_start(&isr_timer, K_MSEC(5), K_NO_WAIT);
	reins_dummy_sync();
	zassert_equal(k_timer_status_get(&isr_timer), 1, "too late");
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("update:barn:water:1 update:barn:water:5");
}

/**
 * @brief Verify that only the open page is updated if two pages watch the same channel.
 *
 * @details
 * Arrange:
 * - "yard/barn" and "yard/stable" both watch the channel "water".
 *
 * Act:
 * - Open one after the other, and publish a value on each of them.
 * - Go home and publish a value.
 *
 * Assert:
 * - Each value reaches only the page that is open.
 * - Nothing is called on the home page, which does not watch the channel.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_two_pages)
{
	open_page("yard/barn");
	trace_clear();
	publish(&water, 1);
	reins_dummy_sync();
	CHECK_TRACE("update:barn:water:1");

	open_page("yard/stable");
	trace_clear();
	publish(&water, 2);
	reins_dummy_sync();
	CHECK_TRACE("update:stable:water:2");

	zassert_ok(reins_home());
	reins_dummy_sync();
	trace_clear();
	publish(&water, 3);
	reins_dummy_sync();
	CHECK_TRACE("");
}

/**
 * @brief Verify that a page can open on top of itself with other arguments.
 *
 * @details
 * Both instances use the same listener. If Reins switched it off when the old one closes,
 * the new one would not get any values.
 *
 * Arrange:
 * - "yard/barn" is open with the argument 1.
 *
 * Act:
 * - Open it again with the argument 2, and publish a value.
 *
 * Assert:
 * - The new page gets the value.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_same_page)
{
	int arg = 1;

	zassert_ok(reins_open("yard/barn", &arg, sizeof(arg)));
	reins_dummy_sync();
	arg = 2;
	zassert_ok(reins_open("yard/barn", &arg, sizeof(arg)));
	reins_dummy_sync();
	zassert_equal(last_arg, 2);
	trace_clear();

	publish(&water, 4);
	reins_dummy_sync();
	CHECK_TRACE("update:barn:water:4");
}

/**
 * @brief Verify that a sender that is late does not reach a page that is closed.
 *
 * @details
 * A sender can be interrupted right before it calls the listener. In the meantime the page
 * may close. The test calls the listener directly to be in this situation.
 *
 * Arrange:
 * - "yard/barn" was open, and is closed.
 *
 * Act:
 * - Call its listener, as a late sender does.
 * - Open "yard/barn" again.
 *
 * Assert:
 * - The late call has no effect, and the page opens with exactly one update.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_late_sender)
{
	open_page("yard/barn");
	zassert_ok(reins_home());
	reins_dummy_sync();
	trace_clear();

	reins_page_find("yard/barn")->listener->callback(&water);
	reins_dummy_sync();
	CHECK_TRACE("");

	open_page("yard/barn");
	reins_dummy_sync();
	CHECK_TRACE("open:barn update:barn:water:0 show:yard/barn close:gate delete");
}

/**
 * @brief Verify that a value is not lost if the channel is busy when the page wants to read it.
 *
 * @details
 * Arrange:
 * - "yard/barn" is open.
 *
 * Act:
 * - Publish a value and lock the channel before the UI thread can run.
 * - Unlock the channel, without publishing anything.
 *
 * Assert:
 * - The page cannot read the value as long as the channel is locked.
 * - After that it gets the value, exactly once.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_busy)
{
	open_page("yard/barn");
	trace_clear();

	k_sched_lock();
	publish(&water, 6);
	zassert_ok(zbus_chan_claim(&water, K_NO_WAIT));
	k_sched_unlock();
	reins_dummy_sync();
	check_busy_trace("update:barn:water:error");

	/* The next tries fail, too. */
	k_sleep(AFTER_RETRY);
	check_busy_trace("update:barn:water:error");

	zassert_ok(zbus_chan_finish(&water));
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("update:barn:water:6");
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("");
}

/**
 * @brief Verify that a page opens although a channel is busy, and that a new try ends with it.
 *
 * @details
 * Arrange:
 * - The channel "water" is locked.
 *
 * Act:
 * - Open "yard/barn", go home before the channel is unlocked, and unlock it.
 * - Open "yard/barn" again while the channel is locked, and unlock it.
 *
 * Assert:
 * - The page opens without a value.
 * - After it has closed, Reins does not try to read the value any more.
 * - The second time, the page gets the value as soon as the channel is free.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_busy_while_opening)
{
	zassert_ok(zbus_chan_claim(&water, K_NO_WAIT));
	open_page("yard/barn");
	check_busy_trace("open:barn update:barn:water:error show:yard/barn close:gate delete");
	zassert_ok(reins_home());
	reins_dummy_sync();
	trace_clear();
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("");

	open_page("yard/barn");
	trace_clear();
	zassert_ok(zbus_chan_finish(&water));
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("update:barn:water:0");
}

/**
 * @brief Verify that Reins does not try again after another error.
 *
 * @details
 * Otherwise a page with a mistake would keep the device busy for ever.
 *
 * Arrange:
 * - Update of "yard/barn" returns -EINVAL.
 *
 * Act:
 * - Open the page, wait, and publish a value.
 *
 * Assert:
 * - Update is called once after open and once for the new value.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_other_error)
{
	update_error = -EINVAL;
	open_page("yard/barn");
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("open:barn update:barn:water:error show:yard/barn close:gate delete");

	publish(&water, 1);
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("update:barn:water:error");
}

/**
 * @brief Verify that the old page goes on if the new one does not open.
 *
 * @details
 * Arrange:
 * - "yard/barn" is open.
 *
 * Act:
 * - Open "yard/stable", which publishes a value and then fails.
 * - Publish another value.
 *
 * Assert:
 * - The old page gets one update with the value that it has missed.
 * - It also gets the value after that, and the page that has failed gets nothing.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_open_fails)
{
	open_page("yard/barn");
	trace_clear();

	failing_page = "yard/stable";
	published_in_open = 8;
	open_page("yard/stable");
	CHECK_TRACE("fail:stable delete update:barn:water:8");

	publish(&water, 9);
	reins_dummy_sync();
	CHECK_TRACE("update:barn:water:9");
}

/**
 * @brief Verify the same if the old page has to close first, because of its memory.
 *
 * @details
 * Arrange:
 * - "yard/meadow" is open, and "yard/forest" does not fit into the page pool next to it.
 *
 * Act:
 * - Open "yard/forest", which publishes a value and then fails.
 * - Publish another value.
 * - Open "yard/forest" again, this time without an error, and publish a value.
 *
 * Assert:
 * - The old page opens again, with one update and the latest value, and gets the next value.
 * - The new page gets its values if it opens.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_open_fails_without_memory)
{
	open_page("yard/meadow");
	trace_clear();

	failing_page = "yard/forest";
	published_in_open = 8;
	open_page("yard/forest");
	CHECK_TRACE("close:meadow delete fail:forest delete "
		    "open:meadow update:meadow:water:8 show:yard/meadow");
	publish(&water, 9);
	reins_dummy_sync();
	CHECK_TRACE("update:meadow:water:9");

	open_page("yard/forest");
	CHECK_TRACE("close:meadow delete open:forest update:forest:water:9 show:yard/forest");
	publish(&water, 10);
	reins_dummy_sync();
	CHECK_TRACE("update:forest:water:10");
}

/**
 * @brief Verify that a sender never waits for the UI thread.
 *
 * @details
 * Arrange:
 * - "yard/barn" is open. The UI thread hangs in open of "yard/stable", as if it was drawing
 *   for a long time. Both pages watch the channel "water".
 *
 * Act:
 * - Publish 100 values, one every 10 ms.
 * - Let the UI thread go on.
 *
 * Assert:
 * - Each value is accepted at once, although the sender does not want to wait.
 * - The new page opens with the last value, and gets no other update.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_sender_does_not_wait)
{
	struct k_sem go_on;

	k_sem_init(&go_on, 0, 1);
	open_page("yard/barn");
	trace_clear();

	open_waits = &go_on;
	zassert_ok(reins_open("yard/stable", NULL, 0));
	k_sleep(K_MSEC(1));
	for (int i = 1; i <= 100; i++) {
		publish(&water, i);
		k_sleep(K_MSEC(10));
	}
	zassert_str_equal(trace_get(), "", "the UI thread was not busy: %s", trace_get());

	open_waits = NULL;
	k_sem_give(&go_on);
	reins_dummy_sync();
	zassert_not_null(strstr(trace_get(), "update:stable:water:100"), "trace: %s", trace_get());
	trace_clear();
	k_sleep(AFTER_RETRY);
	CHECK_TRACE("");
}

/**
 * @brief Verify that only the new page gets updates during a transition.
 *
 * @details
 * Arrange:
 * - "yard/barn" is open. It watches the same channel as "yard/stable".
 *
 * Act:
 * - Open "yard/stable" with a transition, and publish a value before its end.
 * - End the transition, and publish another value.
 *
 * Assert:
 * - "yard/stable" gets both values, the first one at once. "yard/barn" gets none.
 *
 * @see reins_backend::transition_start
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates, test_transition)
{
	open_page("yard/barn");
	test_backend_transitions(true);
	open_page("yard/stable");
	trace_clear();

	publish(&water, 1);
	reins_dummy_sync();
	CHECK_TRACE("update:stable:water:1");
	test_backend_end_transition();
	CHECK_TRACE("show:yard/stable close:barn delete");
	publish(&water, 2);
	reins_dummy_sync();
	CHECK_TRACE("update:stable:water:2");
}

ZTEST_SUITE(reins_updates, NULL, NULL, before, NULL, NULL);
