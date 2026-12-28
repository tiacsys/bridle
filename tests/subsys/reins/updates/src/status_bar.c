/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

/* Longer than Reins waits until it asks an item again */
#define AFTER_RETRY K_MSEC(50)

struct level {
	int value;
};

ZBUS_CHAN_DEFINE(water, struct level, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));

static const char *water_text(void)
{
	static char text[16] = "?";
	struct level level;

	if (zbus_chan_read(&water, &level, K_NO_WAIT) != 0) {
		reins_status_bar_refresh_later();
		return text;
	}
	snprintk(text, sizeof(text), "%d l", level.value);

	return text;
}

static const char *warning_text(void)
{
	struct level level;

	if (zbus_chan_read(&water, &level, K_NO_WAIT) != 0) {
		reins_status_bar_refresh_later();
		return NULL;
	}

	return level.value < 10 ? "Low" : NULL;
}

REINS_STATUS_ITEM_DEFINE(water, 20, water_text);
REINS_STATUS_ITEM_DEFINE(warning, 10, warning_text);
/* Two items can watch the same channel. */
REINS_STATUS_ITEM_WATCH(water, water);
REINS_STATUS_ITEM_WATCH(warning, water);

REINS_TEXT_DEFINE(yard_title, "Yard");

static int page_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

REINS_APP_DEFINE(yard, &yard_title, "gate", struct reins_no_state);
REINS_PAGE_DEFINE(yard, gate, &yard_title, struct reins_no_state, .open = page_open);

static void publish(int value)
{
	const struct level level = {.value = value};

	zassert_ok(zbus_chan_pub(&water, &level, K_NO_WAIT));
}

static void check_bar(const char *expected)
{
	reins_dummy_sync();
	zassert_str_equal(reins_dummy_status_bar(), expected, "bar: %s", reins_dummy_status_bar());
}

/**
 * @brief Verify that an item shows a new value of its channel without any other call.
 *
 * @details
 * Arrange:
 * - Two items watch the channel "water". One of them is only visible below 10 liters.
 *
 * Act:
 * - Publish 50 and then 5 liters.
 *
 * Assert:
 * - The bar shows each value, and the second item appears.
 *
 * @see REINS_STATUS_ITEM_WATCH()
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates_status_bar, test_new_value)
{
	publish(50);
	check_bar("Yard | 50 l");
	publish(5);
	check_bar("Yard | 5 l | Low");
}

/**
 * @brief Verify that an item gets its value later if the channel is busy.
 *
 * @details
 * Arrange:
 * - The bar shows 50 liters.
 *
 * Act:
 * - Publish 60 liters and lock the channel before the UI thread can run.
 * - Unlock the channel, without publishing anything.
 *
 * Assert:
 * - The item keeps its old text as long as the channel is locked, and shows the new value
 *   after that.
 *
 * @see reins_status_bar_refresh_later()
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates_status_bar, test_busy)
{
	publish(50);
	check_bar("Yard | 50 l");

	k_sched_lock();
	publish(60);
	zassert_ok(zbus_chan_claim(&water, K_NO_WAIT));
	k_sched_unlock();
	check_bar("Yard | 50 l");
	/* From here on without reins_dummy_sync(), because it wakes up the UI thread. */
	k_sleep(AFTER_RETRY);
	zassert_str_equal(reins_dummy_status_bar(), "Yard | 50 l");

	zassert_ok(zbus_chan_finish(&water));
	k_sleep(AFTER_RETRY);
	zassert_str_equal(reins_dummy_status_bar(), "Yard | 60 l");
}

ZTEST_SUITE(reins_updates_status_bar, NULL, NULL, NULL, NULL, NULL);
