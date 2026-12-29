/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/dialog.h>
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

/* The product brings the fonts of Chestnut. */
const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = &lv_font_unscii_8,
	[REINS_LVGL_FONT_NORMAL] = &lv_font_unscii_16,
	[REINS_LVGL_FONT_LARGE] = &lv_font_unscii_16,
};

/**
 * @brief Verify that the check finds weak colors.
 *
 * @details
 * The expected values are known: black on white has 21 by definition, and the gray #777777 is
 * the usual example for a text that is almost good enough on white, with 4.48.
 *
 * Arrange:
 * - The colors of Chestnut, but the less important text is dark.
 *
 * Act:
 * - Get the contrast of black, white and gray, and of a gray that RGB565 makes darker.
 * - Check the colors.
 *
 * Assert:
 * - The contrast is as expected, and the order of the colors does not matter.
 * - The result is the lower value of the exact and the rounded colors.
 * - Two pairs are weak: this text on the background and on a surface.
 *
 * @see reins_lvgl_contrast()
 * @see reins_lvgl_check_contrast()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_weak_contrast)
{
	uint32_t colors[REINS_LVGL_COLOR_COUNT];

	zassert_equal(reins_lvgl_contrast(lv_color_black(), lv_color_white()), 2100);
	zassert_equal(reins_lvgl_contrast(lv_color_white(), lv_color_black()), 2100);
	zassert_equal(reins_lvgl_contrast(lv_color_white(), lv_color_white()), 100);
	zassert_equal(reins_lvgl_contrast(lv_color_hex(0x777777), lv_color_white()), 447);
	/* The exact value is 4.18, but RGB565 shows 0x6b6d6b. */
	zassert_equal(reins_lvgl_contrast(lv_color_hex(0x6f6f6f), lv_color_black()), 402);

	memcpy(colors, reins_lvgl_theme.colors, sizeof(colors));
	colors[REINS_LVGL_COLOR_TEXT_MUTED] = REINS_LVGL_RGB(0x705c50);
	zassert_equal(reins_lvgl_check_contrast(colors), 2);
}

/* The color of a part as the user sees it, with the changes for the state of the widget */
static lv_color_t seen(lv_obj_t *obj, lv_part_t part, lv_color_t color)
{
	lv_color32_t recolor = lv_obj_get_style_recolor_recursive(obj, part);

	return lv_color_mix(lv_color_make(recolor.red, recolor.green, recolor.blue), color,
			    recolor.alpha);
}

static int text_contrast(lv_state_t state)
{
	lv_color_t text;
	lv_color_t back;

	lv_obj_add_state(button, state);
	text = seen(label, LV_PART_MAIN, lv_obj_get_style_text_color(label, LV_PART_MAIN));
	back = lv_obj_get_style_bg_opa(button, LV_PART_MAIN) == LV_OPA_COVER
		       ? seen(button, LV_PART_MAIN, lv_obj_get_style_bg_color(button, LV_PART_MAIN))
		       : reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND);
	lv_obj_remove_state(button, state);

	return reins_lvgl_contrast(text, back);
}

/**
 * @brief Verify that the user can read a button in each state.
 *
 * @details
 * Chestnut changes the colors of a button that is pressed or disabled. The check of the roles
 * does not know the resulting colors. A row of a list is a button in other colors.
 *
 * Arrange:
 * - The home page is open. It has one button with a label.
 *
 * Act:
 * - Set each state of the button, once as it is and once in the colors of a row.
 *
 * Assert:
 * - The contrast of the label is always at least 4.5.
 * - A disabled button is empty and has a line at its edge, so the difference is not only the
 *   color.
 *
 * @see reins_lvgl_contrast()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_states)
{
	static const lv_state_t states[] = {LV_STATE_DEFAULT, LV_STATE_FOCUS_KEY, LV_STATE_PRESSED,
					    LV_STATE_DISABLED};
	int as_button[ARRAY_SIZE(states)];
	int as_row[ARRAY_SIZE(states)];
	lv_opa_t filled;
	int32_t line;

	k_sleep(SETTLE);

	/* A test that fails while it holds the lock would stop all others. */
	lvgl_lock();
	ARRAY_FOR_EACH(states, i) {
		as_button[i] = text_contrast(states[i]);
	}

	lv_obj_set_style_bg_color(button, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_text_color(button, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);
	ARRAY_FOR_EACH(states, i) {
		as_row[i] = text_contrast(states[i]);
	}

	lv_obj_add_state(button, LV_STATE_DISABLED);
	filled = lv_obj_get_style_bg_opa(button, LV_PART_MAIN);
	line = lv_obj_get_style_outline_width(button, LV_PART_MAIN);
	lvgl_unlock();

	ARRAY_FOR_EACH(states, i) {
		zassert_true(as_button[i] >= 450, "Button, state %d: %d", states[i], as_button[i]);
		zassert_true(as_row[i] >= 450, "Row, state %d: %d", states[i], as_row[i]);
	}
	zassert_equal(filled, LV_OPA_TRANSP);
	zassert_equal(line, 1);
}

#endif

#ifndef CONFIG_TEST_THEME_INCOMPLETE

/**
 * @brief Verify that the colors of the theme have enough contrast.
 *
 * @details
 * This is how a product checks its own theme. The test runs with Chestnut and with Meadow.
 *
 * Arrange:
 * - The image contains the theme.
 *
 * Act:
 * - Check the colors of the theme.
 *
 * Assert:
 * - No pair of text and background is too weak. The log names those that are.
 *
 * @see reins_lvgl_check_contrast()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_contrast)
{
	zassert_equal(reins_lvgl_check_contrast(reins_lvgl_theme.colors), 0);
}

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

#if defined(CONFIG_MEADOW_THEME)

/**
 * @brief Verify that a theme can leave out the optional roles.
 *
 * @details
 * A theme that is older than a role does not know it. It must still work, and the role has
 * to fit to the rest of the theme.
 *
 * Arrange:
 * - The theme does not set #REINS_LVGL_COLOR_FOCUS, and of the spaces only the normal one,
 *   with 10 pixels.
 *
 * Act:
 * - Get the color and all spaces.
 *
 * Assert:
 * - The color is that of the text.
 * - The spaces are 5, 10 and 15 pixels.
 *
 * @see reins_lvgl_color()
 * @see reins_lvgl_spacing()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_optional_roles)
{
	zassert_equal(lv_color_to_u32(reins_lvgl_color(REINS_LVGL_COLOR_FOCUS)),
		      lv_color_to_u32(reins_lvgl_color(REINS_LVGL_COLOR_TEXT)));

	zassert_equal(reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 5);
	zassert_equal(reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL), 10);
	zassert_equal(reins_lvgl_spacing(REINS_LVGL_SPACING_LARGE), 15);
}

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
 * @brief Verify that a theme can come from a module of the product.
 *
 * @details
 * The theme Meadow is in a separate Zephyr module, in the folder external_theme. It does not
 * build on a theme of LVGL. It has a black background, green buttons, and a padding of 7
 * pixels on the left of each page.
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

/**
 * @brief Verify that a theme of the product can change the look of dialogs.
 *
 * @details
 * Meadow has an option for a green frame. The frame of Reins has the color of less important
 * text.
 *
 * Arrange:
 * - The option of the theme is enabled.
 *
 * Act:
 * - Open a dialog, and read a pixel in the middle of its upper frame.
 *
 * Assert:
 * - The pixel is green.
 *
 * @see reins_lvgl_theme::dialog
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_own_dialog)
{
	static const struct reins_dialog message = {.text = "The paint is dry."};
	lv_area_t area = {0};
	lv_obj_t *box;
	uint16_t pixel;
	int id;

	k_sleep(SETTLE);
	id = reins_dialog_open_system(&message, 0);
	zassert_true(id > 0, "%d", id);
	k_sleep(SETTLE);

	lvgl_lock();
	box = lv_obj_find_by_name(lv_layer_top(), "dialog");
	if (box != NULL) {
		lv_obj_get_coords(box, &area);
	}
	lvgl_unlock();
	zassert_not_null(box);
	pixel = read_pixel((area.x1 + area.x2) / 2, area.y1);
	zassert_ok(reins_dialog_close(id));

	zassert_equal(pixel, 0x07e0);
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

/**
 * @brief Verify that a theme does not need to set any space.
 *
 * @details
 * The spaces came later than the colors and the fonts, so a theme without them is no error.
 *
 * Arrange:
 * - The theme has no array with spaces.
 *
 * Act:
 * - Get all spaces.
 *
 * Assert:
 * - They are 4, 8 and 12 pixels.
 *
 * @see reins_lvgl_spacing()
 *
 * @ingroup bridle_reins_theme_tests
 */
ZTEST(reins_theme, test_no_spacing)
{
	zassert_equal(reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 4);
	zassert_equal(reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL), 8);
	zassert_equal(reins_lvgl_spacing(REINS_LVGL_SPACING_LARGE), 12);
}

#endif

ZTEST_SUITE(reins_theme, NULL, NULL, NULL, NULL, NULL);
