/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The main page */

#include <errno.h>

#include <zephyr/sys/util.h>

#include "bake_app.h"

#define TARGET_STEP 10

REINS_TEXT_DEFINE(bake_colder, "-10");
REINS_TEXT_DEFINE(bake_hotter, "+10");

/* Page state, it exists while the page is open. */
struct main_page {
	struct bake *bake;
	lv_obj_t *temperature;
};

static void show_target(struct main_page *page)
{
	lv_label_set_text_fmt(page->temperature, "%d °C", page->bake->target);
}

static void change_target(struct main_page *page, int step)
{
	bake_change_target(page->bake, step);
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

	page->bake = REINS_APP_STATE(bake, ctx);
	page->temperature = bake_add_value(container);
	cold = bake_add_button(container, &bake_colder, colder, page);
	time = bake_add_button(container, &bake_time, open_time, NULL);
	hot = bake_add_button(container, &bake_hotter, hotter, page);
	if (page->temperature == NULL || cold == NULL || time == NULL || hot == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->temperature, "temperature");
	reins_lvgl_set_id(time, "open-time");
	show_target(page);
	lv_obj_align(cold, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(time, LV_ALIGN_BOTTOM_MID, 0, -28);
	lv_obj_align(hot, LV_ALIGN_BOTTOM_RIGHT, -20, -28);

	return 0;
}

REINS_PAGE_DEFINE(bake, main, &bake_title, struct main_page, .open = main_open);
