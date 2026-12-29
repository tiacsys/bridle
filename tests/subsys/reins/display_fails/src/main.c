/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_display_fails_tests Reins Display Failure Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/*
 * Display that does not draw anything, and does not switch on at the first try
 */

static int attempts;
static bool display_on;

static int test_display_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	return IS_ENABLED(CONFIG_TEST_DISPLAY_NOT_READY) ? -EIO : 0;
}

static int test_display_blanking_off(const struct device *dev)
{
	ARG_UNUSED(dev);

	attempts++;
	if (attempts == 1) {
		return -EIO;
	}
	display_on = true;

	return 0;
}

static int test_display_blanking_on(const struct device *dev)
{
	ARG_UNUSED(dev);

	display_on = false;

	return 0;
}

static int test_display_write(const struct device *dev, const uint16_t x, const uint16_t y,
			      const struct display_buffer_descriptor *desc, const void *buf)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(x);
	ARG_UNUSED(y);
	ARG_UNUSED(desc);
	ARG_UNUSED(buf);

	return 0;
}

static void test_display_get_capabilities(const struct device *dev,
					  struct display_capabilities *capabilities)
{
	ARG_UNUSED(dev);

	*capabilities = (struct display_capabilities){
		.x_resolution = DT_PROP(DT_CHOSEN(zephyr_display), width),
		.y_resolution = DT_PROP(DT_CHOSEN(zephyr_display), height),
		.supported_pixel_formats = PIXEL_FORMAT_RGB_565,
		.current_pixel_format = PIXEL_FORMAT_RGB_565,
	};
}

static int test_display_set_pixel_format(const struct device *dev,
					 const enum display_pixel_format format)
{
	ARG_UNUSED(dev);

	return format == PIXEL_FORMAT_RGB_565 ? 0 : -ENOTSUP;
}

static DEVICE_API(display, test_display_api) = {
	.blanking_on = test_display_blanking_on,
	.blanking_off = test_display_blanking_off,
	.write = test_display_write,
	.get_capabilities = test_display_get_capabilities,
	.set_pixel_format = test_display_set_pixel_format,
};

DEVICE_DT_DEFINE(DT_CHOSEN(zephyr_display), test_display_init, NULL, NULL, NULL, POST_KERNEL,
		 CONFIG_DISPLAY_INIT_PRIORITY, &test_display_api);

/*
 * Test app with two empty pages
 */

static int opened;
static int closed;

REINS_TEXT_DEFINE(lamp_title, "Lamp");

static int page_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	opened++;

	return 0;
}

static void page_close(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	closed++;
}

REINS_APP_DEFINE(lamp, &lamp_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(lamp, main, &lamp_title, struct reins_no_state, .open = page_open,
		  .close = page_close);
REINS_PAGE_DEFINE(lamp, other, &lamp_title, struct reins_no_state, .open = page_open,
		  .close = page_close);

#ifndef CONFIG_TEST_DISPLAY_NOT_READY

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

/**
 * @brief Verify that Reins tries again to switch the display on at the next page change.
 *
 * @details
 * The first call of display_blanking_off() returns -EIO, all others work.
 *
 * Arrange:
 * - Wait until the home page has opened.
 *
 * Act:
 * - Open "lamp/other".
 * - Go back to the home page.
 *
 * Assert:
 * - The home page is open although the display has not switched on, after one
 *   attempt.
 * - The display is on after "lamp/other" has opened, at the second attempt.
 * - There is no further attempt after that.
 * - Only the second page change has a transition: the first one happens while the display is
 *   off, so the old page closes at once.
 *
 * @see display_blanking_off()
 * @see reins_open()
 * @see reins_home()
 *
 * @ingroup bridle_reins_display_fails_tests
 */
ZTEST(reins_display_fails, test_blanking)
{
	/* The UI thread may not have started yet. */
	k_sleep(K_MSEC(100));
	zassert_equal(opened, 1);
	zassert_equal(attempts, 1);
	zassert_false(display_on);

	open_page("lamp/other");
	zassert_equal(opened, 2);
	zassert_equal(attempts, 2);
	zassert_true(display_on);
	/* Without a transition, because nobody would see it. */
	zassert_equal(closed, 1);

	zassert_ok(reins_home());
	k_work_queue_drain(lvgl_get_workqueue(), false);
	zassert_equal(opened, 3);
	zassert_equal(closed, 1);
	k_sleep(K_MSEC(CONFIG_REINS_TRANSITION_DURATION + 10));
	zassert_equal(closed, 2);
	zassert_equal(attempts, 2);
}

#else

/**
 * @brief Verify that Reins stays off if the display is not ready at boot.
 *
 * @details
 * The init function of the display driver returns -EIO, so LVGL does not start
 * either. The rest of the device has to work without Reins.
 *
 * Arrange:
 * - Boot with a display that is not ready.
 *
 * Act:
 * - Call each of the navigation functions.
 *
 * Assert:
 * - No page has opened.
 * - Every function returns -ENODEV.
 * - Nothing has tried to switch the display on.
 *
 * @see reins_open()
 * @see reins_replace()
 * @see reins_back()
 * @see reins_home()
 *
 * @ingroup bridle_reins_display_fails_tests
 */
ZTEST(reins_display_fails, test_not_ready)
{
	k_sleep(K_MSEC(100));

	zassert_equal(reins_open("lamp/other", NULL, 0), -ENODEV);
	zassert_equal(reins_replace("lamp/other", NULL, 0), -ENODEV);
	zassert_equal(reins_back(), -ENODEV);
	zassert_equal(reins_home(), -ENODEV);

	k_sleep(K_MSEC(100));
	zassert_equal(opened, 0);
	zassert_equal(attempts, 0);
}

#endif /* CONFIG_TEST_DISPLAY_NOT_READY */

ZTEST_SUITE(reins_display_fails, NULL, NULL, NULL, NULL, NULL);
