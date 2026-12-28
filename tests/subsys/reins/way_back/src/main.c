/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_way_back_tests Reins Way Back Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

#define HAS_BACK IS_ENABLED(CONFIG_TEST_KEY_BACK)
#define HAS_HOME IS_ENABLED(CONFIG_TEST_KEY_HOME)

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

/**
 * @brief Verify that reins_can() knows which actions the user can trigger.
 *
 * @details
 * There is one image without back and home, one with each of them, and one with both. They come
 * from a key, a knob and an analog joystick.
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
 * - Back and home are only there if the overlay maps them.
 * - The other two are not there.
 *
 * @see reins_can()
 *
 * @ingroup bridle_reins_way_back_tests
 */
ZTEST(reins_way_back, test_can)
{
	zassert_true(reins_can(REINS_ACTION_SELECT));
	zassert_equal(reins_can(REINS_ACTION_BACK), HAS_BACK);
	zassert_equal(reins_can(REINS_ACTION_HOME), HAS_HOME);
	zassert_false(reins_can(REINS_ACTION_UP));
	zassert_false(reins_can(REINS_ACTION_PRODUCT));
}

/**
 * @brief Verify that a page shows a button only if there is no other way back.
 *
 * @details
 * Together, the four images check all combinations of keys and pages.
 *
 * Arrange:
 * - The home page "house/hall" is open.
 *
 * Act:
 * - Open "house/kitchen", and from there "house/pantry".
 * - Go back to "house/kitchen", and then to the home page.
 *
 * Assert:
 * - The home page never needs the button.
 * - "house/kitchen" needs it if there is neither a key for back nor one for home. It makes no
 *   difference whether the user comes from the home page or from "house/pantry".
 * - "house/pantry" needs it if there is no key for back, because home would skip a page.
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
	zassert_equal(needs_button, !HAS_BACK && !HAS_HOME);

	zassert_ok(reins_open("house/pantry", NULL, 0));
	reins_dummy_sync();
	zassert_equal(needs_button, !HAS_BACK);

	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_equal(needs_button, !HAS_BACK && !HAS_HOME);

	needs_button = true;
	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_false(needs_button);
}

ZTEST_SUITE(reins_way_back, NULL, NULL, NULL, NULL, NULL);
