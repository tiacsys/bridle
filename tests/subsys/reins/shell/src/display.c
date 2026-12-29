/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "common.h"

#define LIST_LENGTH 12

/* A box in the lower right corner of the main page. Red and blue are different. */
#define BOX_COLOR 0xff8000
#define BOX_SIZE  40

/*
 * Test app: the main page has one widget of each kind.
 */

REINS_TEXT_DEFINE(shop_title, "Shop");
REINS_TEXT_DEFINE(long_title, "A title that is much too long for the status bar of this display");

static void open_clicked(lv_event_t *event)
{
	reins_open(lv_event_get_user_data(event), NULL, 0);
}

static lv_obj_t *add_button(lv_obj_t *parent, const char *text, const char *page)
{
	lv_obj_t *button = lv_button_create(parent);

	lv_label_set_text(lv_label_create(button), text);
	if (page != NULL) {
		lv_obj_add_event_cb(button, open_clicked, LV_EVENT_CLICKED, (void *)page);
	}

	return button;
}

static lv_obj_t *start_page(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);

	lv_obj_set_flex_flow(container, LV_FLEX_FLOW_COLUMN);

	return container;
}

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = start_page(ctx);
	lv_obj_t *obj;

	/* A quotation mark, a backslash and a line break must not break the JSON. */
	lv_label_set_text(lv_label_create(container), "5\" \\ 20 °C\nnew");

	add_button(container, "Cart", "shop/cart");
	obj = add_button(container, "Sold out", NULL);
	lv_obj_add_state(obj, LV_STATE_DISABLED);
	obj = add_button(container, "Secret", NULL);
	lv_obj_set_hidden(obj, true);

	obj = lv_obj_create(container);
	lv_obj_set_floating(obj, true);
	lv_obj_set_size(obj, BOX_SIZE, BOX_SIZE);
	lv_obj_align(obj, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
	lv_obj_set_style_bg_color(obj, lv_color_hex(BOX_COLOR), 0);
	lv_obj_set_style_border_width(obj, 0, 0);
	lv_obj_set_style_radius(obj, 0, 0);

	return 0;
}

static int widgets_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = start_page(ctx);
	lv_obj_t *obj;

	obj = lv_slider_create(container);
	lv_obj_set_width(obj, 200);
	lv_slider_set_value(obj, 40, LV_ANIM_OFF);
	reins_lvgl_set_id(obj, "volume");
	obj = lv_switch_create(container);
	lv_obj_add_state(obj, LV_STATE_CHECKED);
	obj = lv_checkbox_create(container);
	lv_checkbox_set_text(obj, "Gift");
	obj = add_button(container, "Size", NULL);
	lv_label_set_text(lv_label_create(obj), "Large");
	obj = lv_dropdown_create(container);
	lv_dropdown_set_options(obj, "Red\nBlue");
	lv_dropdown_set_selected(obj, 1);

	return 0;
}

/* A page that only shows what the states look like. The slider is not in a group. */
static int looks_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = start_page(ctx);
	lv_obj_t *obj = lv_slider_create(container);

	lv_group_remove_obj(obj);
	lv_obj_add_state(obj, LV_STATE_FOCUS_KEY | LV_STATE_EDITED);
	lv_slider_set_value(obj, 70, LV_ANIM_OFF);
	add_button(container, "Buy", NULL);

	return 0;
}

/* Longer than the display, so the focus has to scroll. */
static int cart_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = start_page(ctx);

	for (int i = 0; i < LIST_LENGTH; i++) {
		char text[16];

		snprintf(text, sizeof(text), "Item %d", i);
		add_button(container, text, NULL);
	}

	return 0;
}

static void move(void *obj, int32_t value)
{
	lv_obj_set_style_translate_x(obj, value, 0);
}

/* The arguments of the page would be better, but the shell cannot pass any. */
static int add_moving(struct reins_page_context *ctx, uint32_t repeat)
{
	lv_obj_t *label = lv_label_create(start_page(ctx));
	lv_anim_t anim;

	lv_label_set_text(label, "Moving");
	lv_anim_init(&anim);
	lv_anim_set_var(&anim, label);
	lv_anim_set_exec_cb(&anim, move);
	lv_anim_set_values(&anim, 0, 100);
	lv_anim_set_duration(&anim, 60 * MSEC_PER_SEC);
	lv_anim_set_repeat_count(&anim, repeat);
	lv_anim_start(&anim);

	return 0;
}

static int slow_open(struct reins_page_context *ctx)
{
	return add_moving(ctx, 1);
}

static int endless_open(struct reins_page_context *ctx)
{
	return add_moving(ctx, LV_ANIM_REPEAT_INFINITE);
}

static lv_obj_t *add_text(lv_obj_t *parent, const char *text, int32_t x, int32_t y)
{
	lv_obj_t *label = lv_label_create(parent);

	lv_label_set_text(label, text);
	lv_obj_set_pos(label, x, y);

	return label;
}

static lv_obj_t *add_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height)
{
	lv_obj_t *box = lv_obj_create(parent);

	lv_obj_set_pos(box, x, y);
	lv_obj_set_size(box, width, height);
	lv_obj_set_style_pad_all(box, 0, 0);
	lv_obj_set_style_border_width(box, 0, 0);
	lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);

	return box;
}

/* Each text with a problem says which one. The page does not scroll, so what is outside is lost. */
static int tight_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	lv_obj_t *obj;

	lv_obj_set_scrollable(container, false);

	obj = add_text(container, "Cut by its own height", 0, 0);
	lv_obj_set_size(obj, 60, 20);
	reins_lvgl_set_id(obj, "low");

	obj = add_button(container, "Cut by the button", NULL);
	lv_obj_set_pos(obj, 80, 0);
	lv_obj_set_size(obj, 60, 30);
	reins_lvgl_set_id(obj, "narrow");

	add_text(container, "Cut by the page", -20, 40);

	obj = add_text(container, "Ends in dots because it is long", 160, 40);
	lv_label_set_long_mode(obj, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(obj, 100, lv_font_get_line_height(lv_obj_get_style_text_font(obj, 0)));

	/* LVGL has no dots for such a short text, it only shows the first line. */
	obj = add_text(container, "180", 280, 40);
	lv_label_set_long_mode(obj, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(obj, 15, lv_font_get_line_height(lv_obj_get_style_text_font(obj, 0)));

	/* LVGL would let the user scroll to the side, but nobody expects this. */
	add_text(add_box(container, 0, 120, 100, 40), "Too wide for this list", 0, 0);

	add_text(container, "Covered by a box", 0, 80);
	add_box(container, 40, 80, 40, 20);

	add_text(container, "Covered by a text", 160, 80);
	add_text(container, "On top", 200, 85);

	return 0;
}

/* The only page of this suite with a status bar */
static int titled_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

/* Texts that look suspicious, but the user can read all of them. */
static int roomy_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	lv_obj_t *obj;

	/* A list */
	obj = add_box(container, 0, 0, 100, 60);
	for (int i = 0; i < LIST_LENGTH; i++) {
		add_text(obj, "Line", 0, 25 * i);
	}

	/* A box that only scrolls to the side, and one that snaps from page to page */
	obj = add_box(container, 0, 180, 100, 30);
	lv_obj_set_scroll_dir(obj, LV_DIR_HOR);
	add_text(obj, "This is longer than the box", 0, 0);
	obj = add_box(container, 120, 180, 100, 30);
	lv_obj_set_scroll_snap_x(obj, LV_SCROLL_SNAP_START);
	add_text(obj, "First", 0, 0);
	add_text(obj, "Second", 100, 0);

#if LV_USE_TEXTAREA
	/* The user moves the cursor to see the rest. */
	obj = lv_textarea_create(container);
	lv_textarea_set_one_line(obj, true);
	lv_textarea_set_text(obj, "This is longer than the text area");
	lv_obj_set_pos(obj, 230, 180);
	lv_obj_set_width(obj, 80);
#endif

	/* Hidden texts, and boxes over a text that are hidden, empty or nearly transparent */
	lv_obj_set_hidden(add_text(container, "Hidden text", -50, 100), true);
	add_text(container, "Below nothing", 0, 100);
	lv_obj_set_hidden(add_box(container, 0, 100, 80, 20), true);
	lv_obj_set_style_bg_opa(add_box(container, 0, 100, 80, 20), LV_OPA_TRANSP, 0);
	lv_obj_set_style_opa(add_box(container, 0, 100, 80, 20), LV_OPA_TRANSP, 0);
	lv_obj_set_style_opa(add_box(container, 0, 100, 80, 20), LV_OPA_20, 0);

	/* The lines of a font have some empty space, so a missing pixel hides nothing. */
	obj = add_text(container, "Tight", 240, 60);
	lv_obj_set_height(obj, lv_font_get_line_height(lv_obj_get_style_text_font(obj, 0)) - 1);

	/* An icon on a button, next to the text */
	obj = add_button(container, "Save", NULL);
	lv_obj_set_pos(obj, 120, 0);
	lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW);
	lv_label_set_text(lv_label_create(obj), LV_SYMBOL_SAVE);

	/* Dots that are not needed, and dots that belong to the text */
	obj = add_text(container, "Wait...", 120, 60);
	lv_label_set_long_mode(obj, LV_LABEL_LONG_MODE_DOTS);

	/* A text that moves */
	obj = add_text(container, "This text rolls from its start to its end", 180, 100);
	lv_label_set_long_mode(obj, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
	lv_obj_set_width(obj, 80);

	/* The parent shows what is outside of it. */
	obj = add_box(container, 0, 140, 20, 20);
	lv_obj_set_scrollable(obj, false);
	lv_obj_set_overflow_visible(obj, true);
	add_text(obj, "Longer than the box", 0, 0);

	return 0;
}

/* A label of one line that ends with dots if the text is too long */
static void limit_text(lv_obj_t *label, int32_t width)
{
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(label, width,
			lv_font_get_line_height(lv_obj_get_style_text_font(label, 0)));
}

/* Texts that are too long. With the effect of the theme, those of the first two buttons roll. */
static int long_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = start_page(ctx);
	lv_obj_t *obj;

	limit_text(lv_obj_get_child(add_button(container, "First button, which rolls", NULL), 0),
		   100);
	limit_text(lv_obj_get_child(add_button(container, "Second button, which rolls", NULL), 0),
		   100);

	obj = add_button(container, "Disabled button, never rolls", NULL);
	limit_text(lv_obj_get_child(obj, 0), 100);
	lv_obj_add_state(obj, LV_STATE_DISABLED);

	limit_text(add_text(container, "Heading, never rolls", 0, 0), 100);

	/* Rolling to the side does not help here. */
	obj = lv_obj_get_child(add_button(container, "Too low", NULL), 0);
	limit_text(obj, 100);
	lv_obj_set_height(obj, 8);

	return 0;
}

REINS_APP_DEFINE(shop, &shop_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(shop, main, &shop_title, struct reins_no_state, .open = main_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, widgets, &shop_title, struct reins_no_state, .open = widgets_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, looks, &shop_title, struct reins_no_state, .open = looks_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, tight, &shop_title, struct reins_no_state, .open = tight_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, roomy, &shop_title, struct reins_no_state, .open = roomy_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, cart, &shop_title, struct reins_no_state, .open = cart_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, long, &shop_title, struct reins_no_state, .open = long_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, titled, &long_title, struct reins_no_state, .open = titled_open);
REINS_PAGE_DEFINE(shop, slow, &shop_title, struct reins_no_state, .open = slow_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(shop, endless, &shop_title, struct reins_no_state, .open = endless_open,
		  .hide_status_bar = true);

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	/* The first movement only shows the focus. After that, it is visible on every page. */
	run("reins open shop/widgets", 0);
	run("reins action next", 0);
	run("reins action home", 0);
	expect("\"page\":\"shop/main\"");
}

/**
 * @brief Describe texts and buttons
 *
 * The user sees the text of a button only once, so it must not be reported again as a
 * label. A hidden button is not there, and a disabled one is visible, but not usable.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_texts_and_buttons)
{
	const char *answer = run("reins screen", 0);
	const char *sold_out = strstr(answer, "Sold out");

	expect("{\"kind\":\"text\",\"text\":\"5\\u0022 \\u005c 20 °C\\u000anew\"}");
	expect("{\"kind\":\"button\",\"text\":\"Cart\",\"usable\":true,\"focused\":true}");
	expect_not("{\"kind\":\"text\",\"text\":\"Cart\"");
	expect_not("Secret");

	zassert_not_null(sold_out);
	zassert_is_null(strstr(sold_out, "usable"), "Sold out is usable: %s", answer);
}

/**
 * @brief Describe widgets with a value
 *
 * A test program needs their values in the same form, whatever widget it is.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_values)
{
	run("reins open shop/widgets", 0);
	run("reins screen", 0);
	expect("\"value\":40,\"usable\":true,");
	expect("{\"kind\":\"switch\",\"value\":1,");
	expect("{\"kind\":\"switch\",\"text\":\"Gift\",\"value\":0,");
	expect("{\"kind\":\"choice\",\"text\":\"Blue\",");
}

/**
 * @brief Describe an element with two texts
 *
 * A list row has a title and a value. Both belong to the same element, otherwise a test
 * program could not tell to which row a value belongs.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_detail)
{
	run("reins open shop/widgets", 0);
	run("reins screen", 0);
	expect("{\"kind\":\"button\",\"text\":\"Size\",\"detail\":\"Large\",\"usable\":true}");
	expect_not("\"text\":\"Large\"");
}

/**
 * @brief Find an element by its id
 *
 * The slider has no text, so its id is the only way to tell it from others. The other
 * elements have no id. If the option is disabled, there are no ids at all.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_ids)
{
	run("reins open shop/widgets", 0);
	run("reins screen", 0);
	if (IS_ENABLED(CONFIG_REINS_ELEMENT_IDS)) {
		expect("{\"kind\":\"value\",\"id\":\"volume\",\"value\":40,");
		expect("{\"kind\":\"switch\",\"value\":1,");
	} else {
		expect("{\"kind\":\"value\",\"value\":40,");
		expect_not("\"id\"");
	}

	/* Without a widget, nothing happens. */
	reins_lvgl_set_id(NULL, "nothing");
}

/**
 * @brief Press a button that opens a page
 *
 * The answer has to contain the new page already, so that a test program does not have
 * to wait.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_press_button)
{
	run("reins action select", 0);
	expect("\"page\":\"shop/cart\"");
	run("reins action back", 0);
	expect("\"page\":\"shop/main\"");
}

/**
 * @brief Move the focus to the end of a page that is longer than the display
 *
 * The page scrolls, which takes a while. The answer must come after that, so the next
 * one is still the same half a second later. Elements that are not visible any more are
 * not reported.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_focus_and_scrolling)
{
	static char before[CONFIG_SHELL_BACKEND_DUMMY_BUF_SIZE];

	run("reins open shop/cart", 0);
	run("reins screen", 0);
	expect("\"Item 0\",\"usable\":true,\"focused\":true}");
	expect_not("\"Item 11\"");

	/* Wraps around to the end */
	run("reins action previous", 0);
	expect("\"settled\":true");

	strcpy(before, run("reins screen", 0));
	expect("\"Item 11\",\"usable\":true,\"focused\":true}");
	expect_not("\"Item 0\"");
	k_msleep(500);
	zassert_str_equal(before, run("reins screen", 0));
}

/**
 * @brief Open the list of a dropdown and choose another entry
 *
 * LVGL puts the open list next to the page and not into it. The user sees it, so it has
 * to be reported.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_open_dropdown)
{
	static const char list[] = "{\"kind\":\"text\",\"text\":\"Red\\u000aBlue\"}";

	/* Wraps around to the dropdown, which is the last element */
	run("reins open shop/widgets", 0);
	run("reins action previous", 0);
	run("reins screen", 0);
	expect("\"text\":\"Blue\",\"usable\":true,\"focused\":true}");
	expect_not(list);

	run("reins action select", 0);
	run("reins screen", 0);
	expect(list);

	run("reins action up", 0);
	run("reins action select", 0);
	run("reins screen", 0);
	expect("{\"kind\":\"choice\",\"text\":\"Red\",");
	expect_not(list);
}

/**
 * @brief Edit a value
 *
 * A test program has to know whether the next action moves the focus or changes the
 * value.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_editing)
{
	run("reins open shop/widgets", 0);
	run("reins screen", 0);
	expect("\"value\":40,\"usable\":true,\"focused\":true}");

	run("reins action select", 0);
	run("reins action right", 0);
	run("reins screen", 0);
	expect("\"value\":41,\"usable\":true,\"focused\":true,\"editing\":true}");
}

/**
 * @brief Do not take the look of a state for the focus
 *
 * A page can give a widget the look of the focus, for example to show a theme. The user
 * cannot reach this widget. If it was reported as focused or edited, a test program would
 * not find the real focus.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_look_without_focus)
{
	run("reins open shop/looks", 0);
	run("reins screen", 0);
	expect("\"text\":\"Buy\",\"usable\":true,\"focused\":true}");
	expect("\"value\":70}");
	expect_not("editing");
}

/**
 * @brief Pages on which something moves
 *
 * An animation that never ends does not count, otherwise a page with a spinner could
 * not be tested. If another one takes too long, the command answers after
 * CONFIG_REINS_SHELL_TIMEOUT and says that the page has not settled.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_animations)
{
	int64_t start = k_uptime_get();

	run("reins open shop/endless", 0);
	expect("\"settled\":true");
	zassert_true(k_uptime_get() - start < CONFIG_REINS_SHELL_TIMEOUT);

	run("reins open shop/slow", 0);
	expect("\"ok\":true");
	expect("\"page\":\"shop/slow\"");
	expect("\"settled\":false");
}

/**
 * @brief Save a screenshot
 *
 * The page has a box in a corner. Its color in the file shows that the size, the order
 * of the rows and the order of the colors are right.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_capture)
{
	/* RGB565 has only 6 bits for green, so 0x80 becomes 0x82. */
	static const uint8_t expected[] = {0xff, 0x82, 0x00};
	uint8_t pixel[3];
	int width;
	int height;
	FILE *file;

	run("reins capture shop.ppm", 0);
	expect("\"ok\":true");

	file = fopen("shop.ppm", "rb");
	zassert_not_null(file);
	zassert_equal(fscanf(file, "P6\n%d %d\n255", &width, &height), 2);
	zassert_equal(width, 320);
	zassert_equal(height, 240);

	/* The last pixel is in the box, and the one left of the box is not. */
	zassert_ok(fseek(file, -3, SEEK_END));
	zassert_equal(fread(pixel, 1, sizeof(pixel), file), sizeof(pixel));
	zassert_mem_equal(pixel, expected, sizeof(pixel), "%02x%02x%02x", pixel[0], pixel[1],
			  pixel[2]);
	zassert_ok(fseek(file, -3 * (BOX_SIZE + 1), SEEK_END));
	zassert_equal(fread(pixel, 1, sizeof(pixel), file), sizeof(pixel));
	zassert_true(memcmp(pixel, expected, sizeof(pixel)) != 0);
	zassert_ok(fclose(file));
}

/**
 * @brief Find each text that the user cannot read completely
 *
 * The page has one text for each kind of problem, and for each place that can cut a text. The
 * answer also tells the language and the size of the display, because a finding depends on them.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_fit_problems)
{
	int count = 0;

	run("reins open shop/tight", 0);

	for (const char *at = run("reins fit", 0); (at = strstr(at, "\"problem\"")) != NULL; at++) {
		count++;
	}

	expect("\"language\":\"en\",\"languages\":[{\"code\":\"en\",\"name\":\"English\"}],"
	       "\"width\":320,\"height\":240,");
	expect("{\"problem\":\"cut\",\"text\":\"Cut by its own height\"");
	expect("{\"problem\":\"cut\",\"text\":\"Cut by the button\"");
	expect("{\"problem\":\"cut\",\"text\":\"Cut by the page\"");
	expect("{\"problem\":\"shortened\",\"text\":\"Ends in ");
	expect("{\"problem\":\"covered\",\"text\":\"Covered by a box\"");
	expect("{\"problem\":\"covered\",\"text\":\"Covered by a text\"");
	expect("{\"problem\":\"cut\",\"text\":\"180\"");
	expect("{\"problem\":\"cut\",\"text\":\"Too wide for this list\"");
	zassert_equal(count, 8, "%d findings", count);

	if (IS_ENABLED(CONFIG_REINS_ELEMENT_IDS)) {
		expect("\"text\":\"Cut by its own height\",\"id\":\"low\"}");
		/* A button has the id, not its text. */
		expect("\"text\":\"Cut by the button\",\"id\":\"narrow\"}");
	}
}

/**
 * @brief Do not report a text that the user can read
 *
 * The page has texts in boxes that scroll, hidden texts and boxes, an icon on a button, dots
 * that belong to the text, a text that moves, and a parent that does not cut its children.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_fit_no_problems)
{
	run("reins open shop/roomy", 0);
	run("reins fit", 0);
	expect("\"findings\":[]");
}

static void check_long_texts(void)
{
	int count = 0;

	for (const char *at = run("reins fit", 0); (at = strstr(at, "\"problem\"")) != NULL; at++) {
		count++;
	}

	expect("{\"problem\":\"shortened\",\"text\":\"Disabled");
	expect("{\"problem\":\"shortened\",\"text\":\"Heading");
	expect("{\"problem\":\"cut\",\"text\":\"Too low\"");
	if (IS_ENABLED(CONFIG_REINS_LVGL_TEXT_ROLL)) {
		zassert_equal(count, 3, "%d findings", count);
	} else {
		expect("{\"problem\":\"shortened\",\"text\":\"First");
		expect("{\"problem\":\"shortened\",\"text\":\"Second");
		zassert_equal(count, 5, "%d findings", count);
	}
}

/**
 * @brief Do not report a text that rolls
 *
 * This also counts for a text that still has its dots, because it rolls as soon as its element
 * gets the focus. A text that can never roll stays a finding.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_fit_rolling)
{
	run("reins open shop/long", 0);
	check_long_texts();

	/* Now the other text rolls. */
	run("reins action next", 0);
	check_long_texts();
}

/**
 * @brief Only look at the dialog while one is visible
 *
 * The page below has problems, too, but the dialog covers it on purpose.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_fit_dialog)
{
	static const struct reins_dialog dialog = {
		.kind = REINS_DIALOG_CONFIRM,
		.title = "Sure?",
		.yes = "Yes, and never ask me this question again",
		.no = "No",
	};
	int id;

	run("reins open shop/tight", 0);
	id = reins_dialog_open_system(&dialog, 0);
	zassert_true(id > 0);

	run("reins fit", 0);
	expect("\"dialog\":{\"kind\":\"confirm\",\"system\":true}");
	if (IS_ENABLED(CONFIG_REINS_LVGL_TEXT_ROLL)) {
		/* The text of the button rolls. */
		expect("\"findings\":[]");
	} else {
		expect("\"findings\":[{\"problem\":\"shortened\",\"text\":\"Yes, ");
	}
	expect_not("Sure?");
	expect_not("Cut by");

	zassert_ok(reins_dialog_close(id));
}

/**
 * @brief Find a title that the status bar has shortened
 *
 * The status bar adds the dots itself, so LVGL does not know about them.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_fit_status_bar)
{
	run("reins open shop/titled", 0);
	run("reins fit", 0);
	expect("\"findings\":[{\"problem\":\"shortened\",\"text\":\"A title that ");
}

/**
 * @brief A screenshot that cannot be saved
 *
 * The answer contains the reason and the name of the file.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_capture_fails)
{
	run("reins capture /nowhere/shop.ppm", -EIO);
	expect("\"error\":\"The file cannot be written\"");
	expect("\"name\":\"/nowhere/shop.ppm\"");
}

/* 128 characters, one too many */
#define LONG_NAME_16 "abcdefghijklmnop"
#define LONG_NAME_64 LONG_NAME_16 LONG_NAME_16 LONG_NAME_16 LONG_NAME_16
#define LONG_NAME    LONG_NAME_64 LONG_NAME_64

static void read_pixels(const char *name, uint8_t *pixels, size_t size)
{
	FILE *file = fopen(name, "rb");

	zassert_not_null(file, "%s is missing", name);
	zassert_ok(fseek(file, -(long)size, SEEK_END));
	zassert_equal(fread(pixels, 1, size, file), size);
	zassert_ok(fclose(file));
}

/**
 * @brief Save a series of screenshots while other commands run.
 *
 * Arrange:
 * - The app has two pages. They look different.
 *
 * Act:
 * - Start a series of three files, one each 100 ms.
 * - Open the other page after the first file, and try to start another series.
 *
 * Assert:
 * - There are three files, and no fourth one.
 * - The first file shows the old page, and the last one the new page.
 * - The second series does not start.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_capture_series)
{
	static uint8_t first[320 * 240 * 3];
	static uint8_t last[sizeof(first)];

	(void)remove("series-003.ppm");
	run("reins open shop/main", 0);
	run("reins capture series 3 100", 0);
	expect("\"ok\":true");
	run("reins open shop/cart", 0);
	run("reins capture other 2 100", -EBUSY);
	k_sleep(K_MSEC(300));

	read_pixels("series-000.ppm", first, sizeof(first));
	read_pixels("series-002.ppm", last, sizeof(last));
	zassert_true(memcmp(first, last, sizeof(first)) != 0);
	zassert_is_null(fopen("series-003.ppm", "rb"));
}

/**
 * @brief A series that is not possible does not block the next one
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_display, test_capture_series_fails)
{
	run("reins capture series 3", -EINVAL);
	run("reins capture series 0 100", -EINVAL);
	run("reins capture series x 100", -EINVAL);
	run("reins capture series 3 0", -EINVAL);
	expect("\"error\":\"A series needs a number of files and a time in ms\"");
	run("reins capture " LONG_NAME " 3 100", -EINVAL);
	expect("\"error\":\"The name of a series is too long\"");
	run("reins capture /nowhere/series 3 100", -EIO);
	expect("\"error\":\"The file cannot be written\"");
	run("reins capture series 1 100", 0);
}

ZTEST_SUITE(reins_shell_display, NULL, wait_for_shell, before, NULL, NULL);
