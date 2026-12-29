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

REINS_APP_DEFINE(shop, &shop_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(shop, main, &shop_title, struct reins_no_state, .open = main_open);
REINS_PAGE_DEFINE(shop, widgets, &shop_title, struct reins_no_state, .open = widgets_open);
REINS_PAGE_DEFINE(shop, looks, &shop_title, struct reins_no_state, .open = looks_open);
REINS_PAGE_DEFINE(shop, cart, &shop_title, struct reins_no_state, .open = cart_open);
REINS_PAGE_DEFINE(shop, slow, &shop_title, struct reins_no_state, .open = slow_open);
REINS_PAGE_DEFINE(shop, endless, &shop_title, struct reins_no_state, .open = endless_open);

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

ZTEST_SUITE(reins_shell_display, NULL, wait_for_shell, before, NULL, NULL);
