/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <time.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/clock.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_status_bar_tests Reins Status Bar Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* 2026-12-28 12:44:59, in the middle of the second */
#define BEFORE_12_45                                                                               \
	{                                                                                          \
		.tv_sec = 1798461899,                                                              \
		.tv_nsec = 500 * NSEC_PER_MSEC,                                                    \
	}

static bool door_open;
static const char *pressure;
/* How often Reins has asked the item "counter", which is never visible */
static int asked;
static bool kitchen_fails;

/*
 * Items, not in the order in which the user sees them. The clock has the priority 100.
 */

static const char *door_text(void)
{
	return door_open ? "Door" : NULL;
}

static const char *pressure_text(void)
{
	return pressure;
}

static const char *counter_text(void)
{
	asked++;

	return NULL;
}

REINS_STATUS_ITEM_DEFINE(pressure, 20, pressure_text);
REINS_STATUS_ITEM_DEFINE(door, 200, door_text);
REINS_STATUS_ITEM_DEFINE(counter, 20, counter_text);

/*
 * Test app
 */

REINS_TEXT_DEFINE(house_title, "House");
REINS_TEXT_DEFINE(kitchen_title, "Kitchen");
REINS_TEXT_DEFINE(pantry_title, "Pantry");

static int room_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

static int kitchen_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return kitchen_fails ? -EIO : 0;
}

/* Two pages with this state do not fit into the page pool together. */
struct large_state {
	uint8_t data[CONFIG_REINS_PAGE_POOL_SIZE];
};

REINS_APP_DEFINE(house, &house_title, "hall", struct reins_no_state);
REINS_PAGE_DEFINE(house, hall, &house_title, struct reins_no_state, .open = room_open);
REINS_PAGE_DEFINE(house, kitchen, &kitchen_title, struct large_state, .open = kitchen_open);
REINS_PAGE_DEFINE(house, pantry, &pantry_title, struct large_state, .open = room_open);
REINS_PAGE_DEFINE(house, cellar, &house_title, struct reins_no_state, .open = room_open,
		  .hide_status_bar = true);

/*
 * Helpers
 */

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	reins_dummy_sync();
}

static void refresh(void)
{
	reins_status_bar_refresh();
	reins_dummy_sync();
}

static void set_time(const struct timespec *time)
{
	zassert_ok(sys_clock_settime(SYS_CLOCK_REALTIME, time));
}

static void before(void *fixture)
{
	const struct timespec not_set = {0};

	ARG_UNUSED(fixture);

	door_open = false;
	pressure = NULL;
	kitchen_fails = false;
	set_time(&not_set);
	zassert_ok(reins_home());
	reins_dummy_sync();
	refresh();
	asked = 0;
}

/**
 * @brief Verify that the bar shows the title of the page, and the control if it does something.
 *
 * @details
 * Arrange:
 * - The image has a touch panel, so the control leads home. The time is not set.
 *
 * Act:
 * - Open "house/kitchen", from there "house/pantry", and go home.
 *
 * Assert:
 * - The home page has no control, the others have one.
 * - Each page has its own title.
 *
 * @see reins_status::control
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar, test_title_and_control)
{
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");

	open_page("house/kitchen");
	zassert_str_equal(reins_dummy_status_bar(), "[home] Kitchen | --:--");

	open_page("house/pantry");
	zassert_str_equal(reins_dummy_status_bar(), "[home] Pantry | --:--");

	zassert_ok(reins_home());
	reins_dummy_sync();
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");
}

/**
 * @brief Verify that a page can hide the bar.
 *
 * @details
 * Act:
 * - Open "house/cellar", which hides the bar. Refresh the bar.
 * - Go back.
 *
 * Assert:
 * - The bar is not visible, also after the refresh, and Reins does not ask the items.
 * - It is visible again on the home page.
 *
 * @see reins_page::hide_status_bar
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar, test_hidden_by_page)
{
	open_page("house/cellar");
	zassert_str_equal(reins_dummy_status_bar(), "");
	refresh();
	zassert_str_equal(reins_dummy_status_bar(), "");
	zassert_equal(asked, 0);

	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");
}

/**
 * @brief Verify that the bar still belongs to the visible page if another one does not open.
 *
 * @details
 * Arrange:
 * - "house/kitchen" returns an error when it opens.
 *
 * Act:
 * - Open it from the home page. Both are open for a moment.
 * - Open it from "house/cellar", which hides the bar.
 * - Open it from "house/pantry". The two do not fit into the page pool together, so
 *   "house/pantry" closes first, and opens again.
 *
 * Assert:
 * - The bar is the same as before each time.
 *
 * @see reins_page::open
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar, test_page_does_not_open)
{
	kitchen_fails = true;

	open_page("house/kitchen");
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");

	open_page("house/cellar");
	open_page("house/kitchen");
	zassert_str_equal(reins_dummy_status_bar(), "");

	open_page("house/pantry");
	open_page("house/kitchen");
	zassert_str_equal(reins_dummy_status_bar(), "[home] Pantry | --:--");
}

static void refresh_from_interrupt(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	reins_status_bar_refresh();
}

static K_TIMER_DEFINE(interrupt, refresh_from_interrupt, NULL);

/**
 * @brief Verify that items are sorted, can hide themselves, and change when they ask for it.
 *
 * @details
 * Arrange:
 * - The home page is open. The items "door" with the priority 200 and "pressure" with 20 are
 *   hidden.
 *
 * Act:
 * - Give both a text, and wait. Then refresh the bar from this thread.
 * - Hide the door again, and refresh the bar from an interrupt.
 *
 * Assert:
 * - Without a refresh, nothing changes.
 * - The door comes before the clock, and the pressure after it.
 * - After the second refresh, the door is hidden.
 *
 * @see REINS_STATUS_ITEM_DEFINE()
 * @see reins_status_bar_refresh()
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar, test_items)
{
	door_open = true;
	pressure = "3 bar";
	k_sleep(K_MSEC(50));
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");

	refresh();
	zassert_str_equal(reins_dummy_status_bar(), "House | Door | --:-- | 3 bar");

	door_open = false;
	k_timer_start(&interrupt, K_MSEC(1), K_NO_WAIT);
	k_sleep(K_MSEC(50));
	zassert_str_equal(reins_dummy_status_bar(), "House | --:-- | 3 bar");
}

/**
 * @brief Verify that the clock follows the system time, also if it is set while running.
 *
 * @details
 * Arrange:
 * - The time is not set.
 *
 * Act:
 * - Set the time to 12:44:59.5, without and then with a refresh of the bar.
 * - Wait for one second.
 * - Set the time to midnight, and to the last minute of a day.
 * - Set the time back to 1970.
 *
 * Assert:
 * - The clock shows "--:--" until the refresh, and then "12:44".
 * - After one second, it shows "12:45" by itself.
 * - It shows "00:00", "23:59", and then "--:--" again.
 *
 * @see CONFIG_REINS_STATUS_CLOCK
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar, test_clock)
{
	const struct timespec times[] = {
		BEFORE_12_45,
		{.tv_sec = 1798416000},
		{.tv_sec = 1798416000 - 1},
		{.tv_sec = 0},
	};

	set_time(&times[0]);
	k_sleep(K_MSEC(50));
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");
	refresh();
	zassert_str_equal(reins_dummy_status_bar(), "House | 12:44");

	k_sleep(K_SECONDS(1));
	zassert_str_equal(reins_dummy_status_bar(), "House | 12:45");

	set_time(&times[1]);
	refresh();
	zassert_str_equal(reins_dummy_status_bar(), "House | 00:00");
	set_time(&times[2]);
	refresh();
	zassert_str_equal(reins_dummy_status_bar(), "House | 23:59");
	set_time(&times[3]);
	refresh();
	zassert_str_equal(reins_dummy_status_bar(), "House | --:--");
}

/**
 * @brief Verify that the clock wakes the device up only when the minute changes.
 *
 * @details
 * The item "counter" counts how often Reins asks the items.
 *
 * Arrange:
 * - The home page is open.
 *
 * Act:
 * - Wait for two seconds while the time is not set.
 * - Set the time to half a second before the next minute, refresh the bar, and wait for two
 *   seconds.
 * - Do the same, but open "house/cellar" before the minute changes. It hides the bar.
 *
 * Assert:
 * - Nothing happens while the time is not set.
 * - After the refresh, Reins asks the items exactly once more.
 * - While the bar is hidden, it does not ask them.
 * - Back on the home page, the clock shows the current time.
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar, test_clock_wakes_up_once_a_minute)
{
	const struct timespec time = BEFORE_12_45;

	k_sleep(K_SECONDS(2));
	zassert_equal(asked, 0);

	set_time(&time);
	refresh();
	zassert_equal(asked, 1);
	k_sleep(K_SECONDS(2));
	zassert_equal(asked, 2, "asked %d times", asked);

	set_time(&time);
	refresh();
	open_page("house/cellar");
	asked = 0;
	k_sleep(K_SECONDS(2));
	zassert_equal(asked, 0);

	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_str_equal(reins_dummy_status_bar(), "House | 12:45");
}

ZTEST_SUITE(reins_status_bar, NULL, NULL, before, NULL, NULL);
