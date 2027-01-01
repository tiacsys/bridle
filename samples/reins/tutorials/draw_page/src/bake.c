/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The code of the tutorial "Drawing a page", see the documentation of Reins. */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

LOG_MODULE_REGISTER(bake);

#define DEFAULT_TARGET 180
#define MIN_TARGET     50
#define MAX_TARGET     250
#define TARGET_STEP    10

/* Page state, it exists while the page is open. */
struct main_page {
	lv_obj_t *temperature;
	int target;
};

REINS_TEXT_DEFINE(bake_title, "Bake");

static lv_obj_t *add_button(lv_obj_t *parent, const char *text, lv_event_cb_t clicked, void *data)
{
	lv_obj_t *button = lv_button_create(parent);
	lv_obj_t *label;

	if (button == NULL) {
		return NULL;
	}

	label = lv_label_create(button);
	if (label == NULL) {
		return NULL;
	}

	lv_label_set_text(label, text);
	lv_obj_center(label);
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);

	return button;
}

static void change_target(struct main_page *page, int step)
{
	page->target = CLAMP(page->target + step, MIN_TARGET, MAX_TARGET);
	lv_label_set_text_fmt(page->temperature, "%d °C", page->target);
	LOG_INF("Target %d °C", page->target);
}

static void colder(lv_event_t *event)
{
	change_target(lv_event_get_user_data(event), -TARGET_STEP);
}

static void hotter(lv_event_t *event)
{
	change_target(lv_event_get_user_data(event), TARGET_STEP);
}

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct main_page *page = ctx->state;
	lv_obj_t *cold;
	lv_obj_t *hot;

	page->target = DEFAULT_TARGET;
	page->temperature = lv_label_create(container);
	cold = add_button(container, "-10", colder, page);
	hot = add_button(container, "+10", hotter, page);
	if (page->temperature == NULL || cold == NULL || hot == NULL) {
		/* Reins deletes the widgets that were created. */
		return -ENOMEM;
	}

	lv_label_set_text_fmt(page->temperature, "%d °C", page->target);
	lv_obj_set_style_text_font(page->temperature, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
	lv_obj_set_style_text_color(page->temperature, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY),
				    0);
	lv_obj_align(page->temperature, LV_ALIGN_CENTER, 0, -30);
	lv_obj_align(cold, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(hot, LV_ALIGN_BOTTOM_RIGHT, -20, -28);

	return 0;
}

REINS_APP_DEFINE(bake, &bake_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(bake, main, &bake_title, struct main_page, .open = main_open);
