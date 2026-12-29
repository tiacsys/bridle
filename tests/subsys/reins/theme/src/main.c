/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_theme_tests Reins Theme Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to draw */
#define SETTLE K_MSEC(150)

/* The home page, a button in the middle with a label that has no font of its own */
static lv_obj_t *container;
static lv_obj_t *button;
static lv_obj_t *label;

REINS_TEXT_DEFINE(paint_title, "Paint");

static int main_open(struct reins_page_context *ctx)
{
	container = reins_lvgl_container(ctx);
	button = lv_button_create(container);
	lv_obj_set_size(button, 100, 50);
	lv_obj_center(button);
	label = lv_label_create(button);
	lv_label_set_text(label, "Paint");

	return 0;
}

REINS_APP_DEFINE(paint, &paint_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(paint, main, &paint_title, struct reins_no_state, .open = main_open);

#ifdef CONFIG_REINS_LVGL_THEME_CHESTNUT

const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = &lv_font_unscii_8,
	[REINS_LVGL_FONT_NORMAL] = &lv_font_unscii_16,
	[REINS_LVGL_FONT_LARGE] = &lv_font_unscii_16,
};

#endif

#ifndef CONFIG_TEST_THEME_INCOMPLETE

/**
 * @brief Verify that the product decides about all fonts.
 *
 * @details
 * The test runs with a theme of its own, and with Chestnut with other fonts. LVGL
 * itself uses Montserrat 14 if nothing else is configured. This font is disabled
 * here, so the image would not even link if something still used it.
 *
 * Arrange:
 * - The fonts of the theme are UNSCII 8, 16 and 16.
 * - The home page is open. Its label has no font of its own.
 *
 * Act:
 * - Get the font of each role.
 * - Get the default font of LVGL, and the font of the label.
 *
 * Assert:
 * - Each role has the font of the product.
 * - The default font of LVGL and the font of the label are the normal font.
 *
 * @see reins_lvgl_font()
 * @see reins_lvgl_chestnut_fonts
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_fonts)
{
	k_sleep(SETTLE);

	zassert_equal_ptr(reins_lvgl_font(REINS_LVGL_FONT_SMALL), &lv_font_unscii_8);
	zassert_equal_ptr(reins_lvgl_font(REINS_LVGL_FONT_NORMAL), &lv_font_unscii_16);
	zassert_equal_ptr(reins_lvgl_font(REINS_LVGL_FONT_LARGE), &lv_font_unscii_16);

	zassert_equal_ptr(lv_font_get_default(), &lv_font_unscii_16);
	lvgl_lock();
	zassert_equal_ptr(lv_obj_get_style_text_font(label, LV_PART_MAIN), &lv_font_unscii_16);
	lvgl_unlock();
}

#endif /* !CONFIG_TEST_THEME_INCOMPLETE */

#if defined(CONFIG_TEST_THEME) && !defined(CONFIG_TEST_THEME_INCOMPLETE)

static uint16_t read_pixel(uint16_t x, uint16_t y)
{
	const struct device *const display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	uint16_t pixel = 0;
	const struct display_buffer_descriptor desc = {
		.buf_size = sizeof(pixel),
		.width = 1,
		.height = 1,
		.pitch = 1,
	};

	zassert_ok(display_read(display, x, y, &desc, &pixel));

	return pixel;
}

/**
 * @brief Verify that a product can use a theme of its own.
 *
 * @details
 * The theme in theme.c does not build on a theme of LVGL. It has a black background,
 * green buttons, and a padding of 7 pixels on the left of each page.
 *
 * Arrange:
 * - The home page is open and drawn. It has one button in the middle.
 *
 * Act:
 * - Read a pixel in the corner of the display, and one inside the button.
 * - Get the padding and the size of the container.
 *
 * Assert:
 * - The corner is black, and the button is green.
 * - The padding is 7 pixels, and the container still fills the display.
 *
 * @see reins_lvgl_theme::init
 * @see reins_lvgl_theme::apply
 * @see reins_lvgl_theme::page
 * @see reins_lvgl_color()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_own_theme)
{
	lv_area_t area;

	k_sleep(SETTLE);

	lvgl_lock();
	lv_obj_get_coords(button, &area);
	zassert_equal(lv_obj_get_style_pad_left(container, LV_PART_MAIN), 7);
	zassert_equal(lv_obj_get_width(container), 320);
	zassert_equal(lv_obj_get_height(container), 240);
	lvgl_unlock();

	zassert_equal(read_pixel(319, 239), 0x0000);
	zassert_equal(read_pixel(area.x1 + 2, area.y2 - 2), 0x07e0);
}

#endif

#ifdef CONFIG_TEST_THEME_INCOMPLETE

/**
 * @brief Verify that Reins stays off if the theme has no color or no font for a role.
 *
 * @details
 * Otherwise a forgotten color would be black, and a forgotten font would be a NULL
 * pointer in LVGL. The background of the theme is black on purpose, and this is not
 * an error.
 *
 * Arrange:
 * - Boot with a theme that has no #REINS_LVGL_COLOR_ERROR and no
 *   #REINS_LVGL_FONT_LARGE, or no fonts at all.
 *
 * Act:
 * - Go to the home page.
 *
 * Assert:
 * - reins_home() returns -ENODEV.
 * - No page has opened.
 *
 * @see REINS_LVGL_RGB()
 * @see reins_home()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_incomplete)
{
	k_sleep(SETTLE);

	zassert_equal(reins_home(), -ENODEV);
	zassert_is_null(container);
}

#endif

ZTEST_SUITE(reins_theme, NULL, NULL, NULL, NULL, NULL);
