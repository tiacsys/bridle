/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "reins_internal.h"

/**
 * @defgroup bridle_reins_way_back_tests Reins Way Back Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

#define HAS_BACK IS_ENABLED(CONFIG_TEST_KEY_BACK)
#define HAS_HOME IS_ENABLED(CONFIG_TEST_KEY_HOME)

/* The control in the status bar */
#define CONTROL_BACK IS_ENABLED(CONFIG_REINS_STATUS_BAR_CONTROL_BACK)
#define CONTROL_HOME IS_ENABLED(CONFIG_REINS_STATUS_BAR_CONTROL_HOME)

/* Either of them, on a page that does not hide the bar */
#define WAY_BACK (HAS_BACK || CONTROL_BACK)
#define WAY_HOME (HAS_HOME || CONTROL_HOME)

#if DT_NODE_EXISTS(DT_NODELABEL(joystick))
/* It only has to exist, this test does not use it. */
DEVICE_DT_DEFINE(DT_NODELABEL(joystick), NULL, NULL, NULL, NULL, POST_KERNEL,
		 CONFIG_KERNEL_INIT_PRIORITY_DEVICE, NULL);
#endif

/* The answer for the page that has opened last */
static bool needs_button;

REINS_TEXT_DEFINE(house_title, "House");

static int room_open(struct reins_page_context *ctx)
{
	needs_button = reins_needs_back_button(ctx);

	return 0;
}

REINS_APP_DEFINE(house, &house_title, "hall", struct reins_no_state);
REINS_PAGE_DEFINE(house, hall, &house_title, struct reins_no_state, .open = room_open);
REINS_PAGE_DEFINE(house, kitchen, &house_title, struct reins_no_state, .open = room_open);
REINS_PAGE_DEFINE(house, pantry, &house_title, struct reins_no_state, .open = room_open);
REINS_PAGE_DEFINE(house, cellar, &house_title, struct reins_no_state, .open = room_open,
		  .hide_status_bar = true);

/**
 * @brief Verify that reins_can() knows which actions the user can trigger.
 *
 * @details
 * Each image offers back and home in another way: not at all, back with a key, home with a knob,
 * both with an analog joystick, home or back with the control in the status bar.
 *
 * Arrange:
 * - The devicetree maps a key to select.
 * - It maps two other keys to back and home, but this node is disabled.
 * - The overlay of the image maps other inputs to back, to home, or to both.
 *
 * Act:
 * - Ask for select, back, home, an action without a mapping, and one that does not exist.
 *
 * Assert:
 * - Select is there.
 * - Back and home are only there if the overlay maps them, or if the status bar has them.
 * - The other two, and the number 0, are not there.
 *
 * @see reins_can()
 *
 * @ingroup bridle_reins_way_back_tests
 */
ZTEST(reins_way_back, test_can)
{
	zassert_true(reins_can(REINS_ACTION_SELECT));
	zassert_equal(reins_can(REINS_ACTION_BACK), WAY_BACK);
	zassert_equal(reins_can(REINS_ACTION_HOME), WAY_HOME);
	zassert_false(reins_can(0));
	zassert_false(reins_can(REINS_ACTION_UP));
	zassert_false(reins_can(REINS_ACTION_PRODUCT));
}

/**
 * @brief Verify that the build warns if there is a touch panel, but no way to the home page.
 *
 * @details
 * CMake reads the same devicetree and Kconfig options as the C code, but with code of its own.
 *
 * Arrange:
 * - All images have a touch panel. CMakeLists.txt tells the test whether the build has warned.
 *
 * Assert:
 * - The build has warned if the image has no key and no control for back or home.
 * - It has not warned in the other images. A key for back is enough, because it leads to the
 *   home page in the end.
 *
 * @see CONFIG_REINS_TOUCH
 *
 * @ingroup bridle_reins_way_back_tests
 */
ZTEST(reins_way_back, test_build_warning)
{
	zassert_true(IS_ENABLED(CONFIG_REINS_TOUCH));
	zassert_equal(WARNED_NO_WAY_HOME, !WAY_BACK && !WAY_HOME);
}

/**
 * @brief Verify the decision whether a page needs a button, for all combinations.
 *
 * @details
 * The other tests check that the decision gets the right inputs. They only see the
 * combinations that their image offers.
 *
 * Act:
 * - Ask for the home page, the page next to it, and pages further away. Ask for each of them
 *   with and without back, and with and without home.
 *
 * Assert:
 * - The home page never needs the button, and no page needs it if the device offers back.
 * - Home is enough for the page next to the home page, but not for the others.
 *
 * @see reins_needs_back_button()
 *
 * @ingroup bridle_reins_way_back_tests
 */
ZTEST(reins_way_back, test_decision)
{
	static const struct {
		uint8_t depth;
		bool offers_back;
		bool offers_home;
		bool needed;
	} cases[] = {
		{0, false, false, false},       {0, false, true, false},
		{0, true, false, false},        {0, true, true, false},
		{1, false, false, true},        {1, false, true, false},
		{1, true, false, false},        {1, true, true, false},
		{2, false, false, true},        {2, false, true, true},
		{2, true, false, false},        {2, true, true, false},
		{UINT8_MAX, false, true, true}, {UINT8_MAX, true, false, false},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		zassert_equal(
			reins_core_back_button_needed(c->depth, c->offers_back, c->offers_home),
			c->needed, "depth %u, back %d, home %d", c->depth, c->offers_back,
			c->offers_home);
	}
}

/**
 * @brief Verify that a page shows a button only if there is no other way back.
 *
 * @details
 * Arrange:
 * - The home page "house/hall" is open.
 *
 * Act:
 * - Open "house/kitchen", and from there "house/pantry".
 * - Go back to "house/kitchen", and then to the home page.
 *
 * Assert:
 * - The home page never needs the button.
 * - "house/kitchen" needs it if there is neither a key nor a control for back or home. It makes
 *   no difference whether the user comes from the home page or from "house/pantry".
 * - "house/pantry" needs it if there is no key and no control for back, because home would skip
 *   a page.
 *
 * @see reins_needs_back_button()
 *
 * @ingroup bridle_reins_way_back_tests
 */
ZTEST(reins_way_back, test_needs_button)
{
	reins_dummy_sync();
	zassert_false(needs_button);

	zassert_ok(reins_open("house/kitchen", NULL, 0));
	reins_dummy_sync();
	zassert_equal(needs_button, !WAY_BACK && !WAY_HOME);

	zassert_ok(reins_open("house/pantry", NULL, 0));
	reins_dummy_sync();
	zassert_equal(needs_button, !WAY_BACK);

	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_equal(needs_button, !WAY_BACK && !WAY_HOME);

	needs_button = true;
	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_false(needs_button);
}

/**
 * @brief Verify that the control does not count on a page that hides the status bar.
 *
 * @details
 * Arrange:
 * - "house/cellar" hides the status bar.
 *
 * Act:
 * - Open it from the home page, go back, and open it from "house/kitchen".
 *
 * Assert:
 * - Next to the home page, it needs the button if there is no key for back or home.
 * - On top of "house/kitchen", it needs the button if there is no key for back.
 *
 * @see reins_page::hide_status_bar
 *
 * @ingroup bridle_reins_way_back_tests
 */
ZTEST(reins_way_back, test_hidden_status_bar)
{
	zassert_ok(reins_open("house/cellar", NULL, 0));
	reins_dummy_sync();
	zassert_equal(needs_button, !HAS_BACK && !HAS_HOME);

	zassert_ok(reins_home());
	reins_dummy_sync();
	zassert_ok(reins_open("house/kitchen", NULL, 0));
	reins_dummy_sync();
	zassert_ok(reins_open("house/cellar", NULL, 0));
	reins_dummy_sync();
	zassert_equal(needs_button, !HAS_BACK);

	zassert_ok(reins_home());
	reins_dummy_sync();
}

ZTEST_SUITE(reins_way_back, NULL, NULL, NULL, NULL, NULL);
