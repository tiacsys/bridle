/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The code of the tutorial "A second page", see the documentation of Reins. */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

LOG_MODULE_REGISTER(bake);

#define DEFAULT_TARGET  180
#define MIN_TARGET      50
#define MAX_TARGET      250
#define TARGET_STEP     10
#define DEFAULT_MINUTES 30
#define MIN_MINUTES     5
#define MAX_MINUTES     120
#define MINUTES_STEP    5

/* App state, it survives page changes. */
struct bake {
	/* 0 means that the default is not set yet. */
	int target;
	int minutes;
};

/* Page states, each exists while its page is open. */
struct main_page {
	struct bake *bake;
	lv_obj_t *temperature;
};

struct time_page {
	struct bake *bake;
	lv_obj_t *minutes;
};

REINS_TEXT_DEFINE(bake_title, "Bake");
REINS_TEXT_DEFINE(time_title, "Time");

/* Both pages call this, because each of them can be the first one. */
static struct bake *get_bake(const struct reins_page_context *ctx)
{
	struct bake *bake = ctx->app_state;

	if (bake->target == 0) {
		bake->target = DEFAULT_TARGET;
		bake->minutes = DEFAULT_MINUTES;
	}

	return bake;
}

static lv_obj_t *add_value(lv_obj_t *parent)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_obj_set_style_text_font(label, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
		lv_obj_set_style_text_color(label, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY), 0);
		lv_obj_align(label, LV_ALIGN_CENTER, 0, -30);
	}

	return label;
}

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
	struct bake *bake = page->bake;

	bake->target = CLAMP(bake->target + step, MIN_TARGET, MAX_TARGET);
	lv_label_set_text_fmt(page->temperature, "%d °C", bake->target);
	LOG_INF("Target %d °C", bake->target);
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

	page->bake = get_bake(ctx);
	page->temperature = add_value(container);
	cold = add_button(container, "-10", colder, page);
	time = add_button(container, reins_text(&time_title), open_time, NULL);
	hot = add_button(container, "+10", hotter, page);
	if (page->temperature == NULL || cold == NULL || time == NULL || hot == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->temperature, "temperature");
	reins_lvgl_set_id(time, "open-time");
	lv_label_set_text_fmt(page->temperature, "%d °C", page->bake->target);
	lv_obj_align(cold, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(time, LV_ALIGN_BOTTOM_MID, 0, -28);
	lv_obj_align(hot, LV_ALIGN_BOTTOM_RIGHT, -20, -28);

	return 0;
}

static void change_minutes(struct time_page *page, int step)
{
	struct bake *bake = page->bake;

	bake->minutes = CLAMP(bake->minutes + step, MIN_MINUTES, MAX_MINUTES);
	lv_label_set_text_fmt(page->minutes, "%d min", bake->minutes);
	LOG_INF("Baking time %d min", bake->minutes);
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

	page->bake = get_bake(ctx);
	page->minutes = add_value(container);
	less = add_button(container, "-5", shorter, page);
	done = add_button(container, "Back", back, NULL);
	more = add_button(container, "+5", longer, page);
	if (page->minutes == NULL || less == NULL || done == NULL || more == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(more, "longer");
	lv_label_set_text_fmt(page->minutes, "%d min", page->bake->minutes);
	lv_obj_align(less, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(done, LV_ALIGN_BOTTOM_MID, 0, -28);
	lv_obj_align(more, LV_ALIGN_BOTTOM_RIGHT, -20, -28);

	return 0;
}

REINS_APP_DEFINE(bake, &bake_title, "main", struct bake);
REINS_PAGE_DEFINE(bake, main, &bake_title, struct main_page, .open = main_open);
REINS_PAGE_DEFINE(bake, time, &time_title, struct time_page, .open = time_open);
