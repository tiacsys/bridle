/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* An app that causes trouble, to test that the stories notice it. */

#include <errno.h>

#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include <nsi_main.h>

#define COUNT_PERIOD 200
#define COUNT_END    5
#define COARSE_STEP  5

REINS_TEXT_DEFINE(trouble_title, "Trouble");
REINS_TEXT_DEFINE(trouble_bread, "Rye bread");
REINS_TRANSLATION_DEFINE(de, trouble_bread, "Roggenvollkornbrot");

struct main_page {
	lv_obj_t *counter;
	lv_timer_t *timer;
	int count;
	int coarse;
};

static void open_page(lv_event_t *event)
{
	reins_open(lv_event_get_user_data(event), NULL, 0);
}

static void stop(lv_event_t *event)
{
	ARG_UNUSED(event);

	nsi_exit(3);
}

static void count(lv_timer_t *timer)
{
	struct main_page *page = lv_timer_get_user_data(timer);

	page->count++;
	if (page->count < COUNT_END) {
		lv_label_set_text_fmt(page->counter, "%d", page->count);
	} else {
		lv_label_set_text(page->counter, "done");
		lv_timer_pause(timer);
	}
}

static void start_count(lv_event_t *event)
{
	struct main_page *page = lv_event_get_user_data(event);

	lv_timer_resume(page->timer);
}

/* A slider that only has every fifth value */
static void coarse_moved(lv_event_t *event)
{
	struct main_page *page = lv_event_get_user_data(event);
	lv_obj_t *slider = lv_event_get_target_obj(event);

	page->coarse += lv_slider_get_value(slider) > page->coarse ? COARSE_STEP : -COARSE_STEP;
	lv_slider_set_value(slider, page->coarse, LV_ANIM_OFF);
}

static void add_button(lv_obj_t *parent, const char *text, const char *id, lv_event_cb_t clicked,
		       void *data)
{
	lv_obj_t *button = lv_button_create(parent);

	lv_label_set_text(lv_label_create(button), text);
	if (id != NULL) {
		reins_lvgl_set_id(button, id);
	}
	if (clicked != NULL) {
		lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);
	}
}

static lv_obj_t *add_slider(lv_obj_t *parent, const char *id)
{
	lv_obj_t *slider = lv_slider_create(parent);

	lv_obj_set_width(slider, 80);
	lv_slider_set_range(slider, 0, 10);
	reins_lvgl_set_id(slider, id);

	return slider;
}

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct main_page *page = ctx->state;
	lv_obj_t *note = lv_label_create(container);

	lv_obj_set_flex_flow(container, LV_FLEX_FLOW_ROW_WRAP);
	lv_label_set_text(note, "Only a text");
	reins_lvgl_set_id(note, "note");
	add_button(container, "Twin", NULL, NULL, NULL);
	add_button(container, "Twin", NULL, NULL, NULL);
	add_button(container, "Harmless", "harmless", NULL, NULL);
	add_button(container, "Broken", "open-broken", open_page, "trouble/broken");
	add_button(container, "Other", "open-other", open_page, "trouble/other");
	add_button(container, "Stop", "stop", stop, NULL);
	add_button(container, "Count", "count", start_count, page);

	page->counter = lv_label_create(container);
	lv_label_set_text(page->counter, "0");
	reins_lvgl_set_id(page->counter, "counter");

	add_slider(container, "level");
	lv_obj_add_event_cb(add_slider(container, "coarse"), coarse_moved, LV_EVENT_VALUE_CHANGED,
			    page);

	page->timer = lv_timer_create(count, COUNT_PERIOD, page);
	lv_timer_pause(page->timer);

	return 0;
}

static void main_close(struct reins_page_context *ctx)
{
	struct main_page *page = ctx->state;

	lv_timer_delete(page->timer);
}

static int other_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

/* The library has to notice this text on its own. */
static int tight_open(struct reins_page_context *ctx)
{
	lv_obj_t *label = lv_label_create(reins_lvgl_container(ctx));

	lv_label_set_text(label, "Too long for 40 pixels");
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
	lv_obj_set_width(label, 40);
	reins_lvgl_set_id(label, "tight");

	return 0;
}

/* There is enough space for the English text, but not for the German one. */
static int bread_open(struct reins_page_context *ctx)
{
	lv_obj_t *label = lv_label_create(reins_lvgl_container(ctx));

	reins_lvgl_set_text(label, &trouble_bread);
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
	lv_obj_set_width(label, 110);
	reins_lvgl_set_id(label, "bread");

	return 0;
}

static int broken_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return -EIO;
}

REINS_APP_DEFINE(trouble, &trouble_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(trouble, main, &trouble_title, struct main_page, .open = main_open,
		  .close = main_close);
REINS_PAGE_DEFINE(trouble, other, &trouble_title, struct reins_no_state, .open = other_open);
REINS_PAGE_DEFINE(trouble, tight, &trouble_title, struct reins_no_state, .open = tight_open);
REINS_PAGE_DEFINE(trouble, bread, &trouble_title, struct reins_no_state, .open = bread_open);
REINS_PAGE_DEFINE(trouble, broken, &trouble_title, struct reins_no_state, .open = broken_open);
