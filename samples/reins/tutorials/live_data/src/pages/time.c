/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The page for the baking time */

#include <errno.h>

#include <zephyr/sys/util.h>

#include "bake_app.h"

#define MINUTES_STEP 5

REINS_TEXT_DEFINE(bake_shorter, "-5");
REINS_TEXT_DEFINE(bake_longer, "+5");
REINS_TEXT_DEFINE(bake_back, "Back");

/* Page state, it exists while the page is open. */
struct time_page {
	struct bake *bake;
	lv_obj_t *minutes;
};

static void show_minutes(struct time_page *page)
{
	lv_label_set_text_fmt(page->minutes, "%d min", page->bake->minutes);
}

static void change_minutes(struct time_page *page, int step)
{
	bake_change_minutes(page->bake, step);
	show_minutes(page);
}

static void shorter(lv_event_t *event)
{
	change_minutes(lv_event_get_user_data(event), -MINUTES_STEP);
}

static void longer(lv_event_t *event)
{
	change_minutes(lv_event_get_user_data(event), MINUTES_STEP);
}

static void back(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_back();
}

static int time_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct time_page *page = ctx->state;
	lv_obj_t *less;
	lv_obj_t *done;
	lv_obj_t *more;

	page->bake = REINS_APP_STATE(bake, ctx);
	page->minutes = bake_add_value(container);
	less = bake_add_button(container, &bake_shorter, shorter, page);
	done = bake_add_button(container, &bake_back, back, NULL);
	more = bake_add_button(container, &bake_longer, longer, page);
	if (page->minutes == NULL || less == NULL || done == NULL || more == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(more, "longer");
	show_minutes(page);
	lv_obj_align(less, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(done, LV_ALIGN_BOTTOM_MID, 0, -28);
	lv_obj_align(more, LV_ALIGN_BOTTOM_RIGHT, -20, -28);

	return 0;
}

REINS_PAGE_DEFINE(bake, time, &bake_time, struct time_page, .open = time_open);
