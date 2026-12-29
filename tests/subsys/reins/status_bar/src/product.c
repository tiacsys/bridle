/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>

#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_status_bar.h>
#include <bridle/reins/reins.h>

/* Longer than LVGL needs to read the touch panel */
#define SETTLE K_MSEC(150)

static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

static const struct reins_page *current;
static lv_obj_t *container;

/*
 * The bar of the product: one label with everything in it, and a touch anywhere triggers
 * the control.
 */

static lv_obj_t *label;
static char line[64];
static reins_action_t control;

static void clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_backend.action(control);
}

static int product_create(lv_obj_t *bar)
{
	label = lv_label_create(bar);
	if (label == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text_static(label, line);
	lv_obj_add_event_cb(bar, clicked, LV_EVENT_CLICKED, NULL);

	return 0;
}

static void product_show(lv_obj_t *bar, const struct reins_status *status)
{
	const struct reins_status_item *item = reins_status_item_next(NULL);

	control = status->control;
	lv_obj_set_clickable(bar, control != 0);
	snprintf(line, sizeof(line), "%s, %s", status->title, item->text());
	lv_label_set_text_static(label, line);
}

const struct reins_lvgl_status_bar reins_lvgl_status_bar = {
	.create = product_create,
	.show = product_show,
};

static const char *speed = "slow";

static const char *speed_text(void)
{
	return speed;
}

REINS_STATUS_ITEM_DEFINE(speed, 10, speed_text);

REINS_TEXT_DEFINE(car_title, "Car");
REINS_TEXT_DEFINE(radio_title, "Radio");

static int page_open(struct reins_page_context *ctx)
{
	current = ctx->page;
	container = reins_lvgl_container(ctx);

	return 0;
}

REINS_APP_DEFINE(house, &car_title, "car", struct reins_no_state);
REINS_PAGE_DEFINE(house, car, &car_title, struct reins_no_state, .open = page_open);
REINS_PAGE_DEFINE(house, radio, &radio_title, struct reins_no_state, .open = page_open);

static void sync(void)
{
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

/**
 * @brief Verify that a product can draw the status bar itself.
 *
 * @details
 * The image defines a bar of its own, with a height of 40 pixels.
 *
 * Act:
 * - Open another page, change the item, and tap the bar.
 *
 * Assert:
 * - The bar gets the title of each page and the text of the item.
 * - The container of the page begins at 40 pixels.
 * - After the tap, the home page is open.
 *
 * @see CONFIG_REINS_STATUS_BAR_PRODUCT
 * @see reins_lvgl_status_bar
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_product, test_product_bar)
{
	sync();
	zassert_str_equal(line, "Car, slow");

	zassert_ok(reins_open("house/radio", NULL, 0));
	sync();
	zassert_str_equal(line, "Radio, slow");

	speed = "fast";
	reins_status_bar_refresh();
	sync();
	zassert_str_equal(line, "Radio, fast");

	lvgl_lock();
	lv_obj_update_layout(container);
	zassert_equal(lv_obj_get_y(container), 40);
	zassert_equal(lv_obj_get_height(container), 200);
	lvgl_unlock();

	input_report_abs(touch, INPUT_ABS_X, 120, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, 20, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(SETTLE);
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(SETTLE);
	zassert_equal_ptr(current, reins_page_find("house/car"));
	zassert_str_equal(line, "Car, fast");
}

ZTEST_SUITE(reins_status_bar_product, NULL, NULL, NULL, NULL, NULL);
