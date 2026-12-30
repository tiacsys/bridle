/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/reins.h>
#include <reins_assets.h>

/**
 * @defgroup bridle_reins_assets_tests Reins Asset Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than a page change, and than loading a picture from slow flash */
#define SETTLE K_MSEC(1200)

#define WIDTH  DT_PROP(DT_CHOSEN(zephyr_display), width)
#define HEIGHT DT_PROP(DT_CHOSEN(zephyr_display), height)

#define HAS_ASSETS IS_ENABLED(CONFIG_REINS_ASSETS)

static const struct device *const display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));

/* The image widget of the page "bench/image", or NULL */
static lv_obj_t *image;

REINS_TEXT_DEFINE(title, "Bench");

REINS_APP_DEFINE(bench, &title, "main", struct reins_no_state);

static int main_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

REINS_PAGE_DEFINE(bench, main, &title, struct reins_no_state, .open = main_open);

static int picture_open(struct reins_page_context *ctx)
{
	reins_lvgl_set_background(ctx, &asset_bright);

	return 0;
}

REINS_PAGE_DEFINE(bench, picture, &title, struct reins_no_state, .open = picture_open,
		  .assets = REINS_ASSETS(&asset_bright));

/* The mistake of an app: the page uses an asset that it does not name. */
REINS_PAGE_DEFINE(bench, undeclared, &title, struct reins_no_state, .open = picture_open,
		  .assets = REINS_ASSETS(&asset_hole));

static int image_open(struct reins_page_context *ctx)
{
	image = lv_image_create(reins_lvgl_container(ctx));
	lv_obj_center(image);
	reins_lvgl_set_asset(ctx, image, &asset_hole);

	return 0;
}

static void image_close(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	image = NULL;
}

REINS_PAGE_DEFINE(bench, image, &title, struct reins_no_state, .open = image_open,
		  .close = image_close, .assets = REINS_ASSETS(&asset_bright, &asset_hole));

/*
 * Helpers
 */

static uint16_t rgb565(lv_color_t color)
{
	return lv_color_to_u16(color);
}

/* The color of a pixel on the display */
static uint16_t pixel(int x, int y)
{
	static uint16_t shot[WIDTH * HEIGHT];
	const struct display_buffer_descriptor desc = {
		.buf_size = sizeof(shot),
		.width = WIDTH,
		.height = HEIGHT,
		.pitch = WIDTH,
	};

	zassert_ok(display_read(display, 0, 0, &desc, shot));

	return shot[y * WIDTH + x];
}

/* Each part of the color may be one step off, because LVGL rounds when it mixes colors. */
static void assert_close(uint16_t actual, uint16_t expected)
{
	int red = (actual >> 11) - (expected >> 11);
	int green = ((actual >> 5) & 0x3f) - ((expected >> 5) & 0x3f);
	int blue = (actual & 0x1f) - (expected & 0x1f);

	zassert_true(IN_RANGE(red, -1, 1) && IN_RANGE(green, -2, 2) && IN_RANGE(blue, -1, 1),
		     "0x%04x instead of 0x%04x", actual, expected);
}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	k_sleep(SETTLE);
}

static uint16_t background(void)
{
	return rgb565(reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
}

/* A color of the picture behind the layer in the color of the background */
static uint16_t covered(uint32_t color)
{
	return rgb565(lv_color_mix(lv_color_hex(color),
				   reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND),
				   reins_lvgl_theme.picture_opa));
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	zassert_ok(reins_home());
	k_sleep(SETTLE);
}

/**
 * @brief Verify that the background of a page is its picture.
 *
 * @details
 * The picture is a square, white with a red strip on its left quarter. The display is not a square,
 * so the build cuts off what does not fit.
 *
 * Act:
 * - Open a page with the picture, and go back.
 *
 * Assert:
 * - The left edge is red and the middle is white, both mixed with the color of the background.
 * - The last page has the plain background.
 * - Without CONFIG_REINS_ASSETS, all pages have the plain background.
 *
 * @see reins_lvgl_set_background()
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_assets, test_background)
{
	uint16_t left;
	uint16_t middle;

	open_page("bench/picture");
	left = pixel(2, HEIGHT / 2);
	middle = pixel(WIDTH / 2, HEIGHT / 2);
	zassert_ok(reins_back());
	k_sleep(SETTLE);

	assert_close(left, HAS_ASSETS ? covered(0xff0000) : background());
	assert_close(middle, HAS_ASSETS ? covered(0xffffff) : background());
	zassert_equal(pixel(WIDTH / 2, HEIGHT / 2), background());
}

/**
 * @brief Verify that a page without its picture is still a page.
 *
 * @details
 * Act:
 * - Open a page that uses an asset, but does not name it in its definition.
 *
 * Assert:
 * - The page is open and has the plain background.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_assets, test_undeclared)
{
	open_page("bench/undeclared");

	zassert_equal(pixel(WIDTH / 2, HEIGHT / 2), background());
}

/**
 * @brief Verify that an image widget shows an asset with its own size and its empty parts.
 *
 * @details
 * The left half of the picture is blue, and the right half is empty.
 *
 * Act:
 * - Open a page with the picture in its middle.
 *
 * Assert:
 * - The widget has the size from the build.
 * - The left half is blue without any layer, and the right half shows the page.
 *
 * @see reins_lvgl_set_asset()
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_assets, test_image)
{
	int32_t width;
	int32_t height;

	Z_TEST_SKIP_IFNDEF(CONFIG_REINS_ASSETS);

	open_page("bench/image");
	lvgl_lock();
	width = lv_obj_get_width(image);
	height = lv_obj_get_height(image);
	lvgl_unlock();

	zassert_equal(width, 40);
	zassert_equal(height, 20);
	assert_close(pixel(WIDTH / 2 - 10, HEIGHT / 2), 0x001f);
	zassert_equal(pixel(WIDTH / 2 + 10, HEIGHT / 2), background());
}

/**
 * @brief Verify that the user can read every text over every picture.
 *
 * @details
 * Act:
 * - Check the contrast with the theme, and with a picture that has no layer.
 *
 * Assert:
 * - The theme has no color with too little contrast, the other one has some.
 *
 * @see reins_lvgl_check_picture_contrast()
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_assets, test_contrast)
{
	zassert_equal(reins_lvgl_check_picture_contrast(reins_lvgl_theme.colors,
							reins_lvgl_theme.picture_opa),
		      0);
	zassert_true(reins_lvgl_check_picture_contrast(reins_lvgl_theme.colors, LV_OPA_COVER) > 0);
}

ZTEST_SUITE(reins_assets, NULL, NULL, before, NULL, NULL);
