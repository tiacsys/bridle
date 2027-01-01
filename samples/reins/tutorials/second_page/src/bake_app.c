/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* What the pages of the app share */

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "bake_app.h"

LOG_MODULE_REGISTER(bake);

#define DEFAULT_TARGET  180
#define MIN_TARGET      50
#define MAX_TARGET      250
#define DEFAULT_MINUTES 30
#define MIN_MINUTES     5
#define MAX_MINUTES     120

REINS_TEXT_DEFINE(bake_title, "Bake");
REINS_TEXT_DEFINE(bake_time, "Time");

void bake_change_target(struct bake *bake, int step)
{
	bake->target = CLAMP(bake->target + step, MIN_TARGET, MAX_TARGET);
	LOG_INF("Target %d °C", bake->target);
}

void bake_change_minutes(struct bake *bake, int step)
{
	bake->minutes = CLAMP(bake->minutes + step, MIN_MINUTES, MAX_MINUTES);
	LOG_INF("Baking time %d min", bake->minutes);
}

lv_obj_t *bake_add_value(lv_obj_t *parent)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_obj_set_style_text_font(label, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
		lv_obj_set_style_text_color(label, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY), 0);
		lv_obj_align(label, LV_ALIGN_CENTER, 0, -30);
	}

	return label;
}

lv_obj_t *bake_add_button(lv_obj_t *parent, const struct reins_text *text, lv_event_cb_t clicked,
			  void *data)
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

	reins_lvgl_set_text(label, text);
	lv_obj_center(label);
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);

	return button;
}

static void bake_init(void *state)
{
	struct bake *bake = state;

	bake->target = DEFAULT_TARGET;
	bake->minutes = DEFAULT_MINUTES;
}

REINS_APP_DEFINE(bake, &bake_title, "main", struct bake, .init = bake_init);
