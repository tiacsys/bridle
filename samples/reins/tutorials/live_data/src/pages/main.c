/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The main page */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/zbus/zbus.h>

#include "bake_app.h"
#include "service/heater.h"

#define TARGET_STEP 10

REINS_TEXT_DEFINE(bake_target, "Target %d °C");
REINS_TEXT_DEFINE(bake_colder, "-10");
REINS_TEXT_DEFINE(bake_hotter, "+10");

/* Page state, it exists while the page is open. */
struct main_page {
	lv_obj_t *temperature;
	lv_obj_t *target;
};

static void show_target(struct main_page *page)
{
	lv_label_set_text_fmt(page->target, reins_text(&bake_target), heater_target());
}

static void change_target(struct main_page *page, int step)
{
	bake_change_target(step);
	show_target(page);
}

static void colder(lv_event_t *event)
{
	change_target(lv_event_get_user_data(event), -TARGET_STEP);
}

static void hotter(lv_event_t *event)
{
	change_target(lv_event_get_user_data(event), TARGET_STEP);
}

static void open_time(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_open("bake/time", NULL, 0);
}

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct main_page *page = ctx->state;
	lv_obj_t *cold;
	lv_obj_t *time;
	lv_obj_t *hot;

	page->temperature = bake_add_value(container);
	page->target = lv_label_create(container);
	cold = bake_add_button(container, &bake_colder, colder, page);
	time = bake_add_button(container, &bake_time, open_time, NULL);
	hot = bake_add_button(container, &bake_hotter, hotter, page);
	if (page->temperature == NULL || page->target == NULL || cold == NULL || time == NULL ||
	    hot == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->temperature, "temperature");
	reins_lvgl_set_id(page->target, "target");
	reins_lvgl_set_id(hot, "hotter");
	lv_label_set_text(page->temperature, "--");
	show_target(page);
	lv_obj_align(page->target, LV_ALIGN_CENTER, 0, 5);
	lv_obj_align(cold, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(time, LV_ALIGN_BOTTOM_MID, 0, -28);
	lv_obj_align(hot, LV_ALIGN_BOTTOM_RIGHT, -20, -28);

	return 0;
}

static int main_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct main_page *page = ctx->state;
	struct heater_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}
	lv_label_set_text_fmt(page->temperature, "%d °C", status.temperature);

	return 0;
}

REINS_PAGE_DEFINE(bake, main, &bake_title, struct main_page, .open = main_open,
		  .update = main_update);
REINS_PAGE_WATCH(bake, main, heater_channel);
