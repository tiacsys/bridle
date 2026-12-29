/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The way from one page to the next. Slide is the only transition so far: one page moves
 * over the other one, from the right edge of the display or to it.
 *
 *    forward: the new page is on top and moves in
 *    backward: the old page is on top and moves out
 *
 * The status bar does not move. It is on top of the pages, unless the page that moves hides
 * it: such a page covers the bar on its way in, or uncovers it on its way out.
 *
 * All changes for the transition are in styles of this file, so at the end nothing is left of
 * them in the containers, whatever the theme or the app has set there.
 *
 * A timer of Zephyr ends the transition, and not the animation of LVGL. The animation stops
 * if the product pauses LVGL, for example while the display is off, and then a service could
 * not open a page any more.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backend.h>

#include "reins_lvgl_internal.h"

/*
 * More widget memory than a transition needs. LVGL draws while both pages are open, and it
 * crashes if it has no memory for that. This takes up to 1.5 KB on a 64-bit system, for all pages
 * of the gallery. The styles and the animation need less than 1 KB.
 */
#define MEMORY_BLOCKS     8
#define MEMORY_BLOCK_SIZE (sizeof(void *) > 4 ? 512 : 320)

/* A widget that keeps its place, or moves, during the transition */
struct layer {
	lv_obj_t *obj;
	lv_style_t style;
};

static struct {
	/** The one that moves comes first. */
	struct layer layers[3];
	/** The page that is going to be open */
	const struct reins_page *page;
	bool running;
} transition;

/* Transparent, and on top of everything. It gets each touch during a transition. */
static lv_obj_t *shield;

static void timer_expired(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	reins_backend_transition_done();
}

static K_TIMER_DEFINE(timer, timer_expired, NULL);

/*
 * Touch
 */

static lv_indev_t *next_pointer(lv_indev_t *indev)
{
	do {
		indev = lv_indev_get_next(indev);
	} while (indev != NULL && lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER);

	return indev;
}

static void block_touch(void)
{
	lv_indev_t *indev = NULL;

	lv_obj_set_hidden(shield, false);
	while ((indev = next_pointer(indev)) != NULL) {
		/* A finger that is still on the old page must not click there any more. */
		lv_indev_reset(indev, NULL);
	}
}

static void allow_touch(void)
{
	lv_indev_t *indev = NULL;

	while ((indev = next_pointer(indev)) != NULL) {
		/* What has happened during the transition can still wait in a queue. */
		lv_indev_read(indev);
		lv_indev_reset(indev, NULL);
		if (lv_indev_get_state(indev) == LV_INDEV_STATE_PRESSED) {
			/* The finger does not belong to the new page before it touches again. */
			lv_indev_wait_release(indev);
		}
	}
	lv_obj_set_hidden(shield, true);
}

/*
 * Slide
 */

/*
 * The container of a page can be transparent, and then the page behind it would be visible.
 * So give it the color that the user sees there anyway.
 */
static void init_layer(struct layer *layer, lv_obj_t *obj)
{
	lv_color_t screen = lv_obj_get_style_bg_color(lv_obj_get_screen(obj), LV_PART_MAIN);
	lv_color_t color = lv_obj_get_style_bg_color(obj, LV_PART_MAIN);
	lv_opa_t opa = lv_obj_get_style_bg_opa(obj, LV_PART_MAIN);

	layer->obj = obj;
	lv_style_init(&layer->style);
	lv_style_set_bg_color(&layer->style, lv_color_mix(color, screen, opa));
	lv_style_set_bg_opa(&layer->style, LV_OPA_COVER);
	lv_style_set_translate_x(&layer->style, 0);
	lv_obj_add_style(obj, &layer->style, LV_PART_MAIN);
}

static void move(void *var, int32_t x)
{
	struct layer *layer = var;

	lv_style_set_translate_x(&layer->style, x);
	lv_obj_refresh_style(layer->obj, LV_PART_MAIN, LV_STYLE_TRANSLATE_X);
}

static void start_animation(bool forward)
{
	int32_t outside = lv_display_get_horizontal_resolution(lv_obj_get_display(shield));
	lv_anim_t anim;

	lv_anim_init(&anim);
	lv_anim_set_var(&anim, &transition.layers[0]);
	lv_anim_set_exec_cb(&anim, move);
	lv_anim_set_values(&anim, forward ? outside : 0, forward ? 0 : outside);
	lv_anim_set_duration(&anim, CONFIG_REINS_TRANSITION_DURATION);
	lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
	(void)lv_anim_start(&anim);
}

static void start_status_bar(lv_obj_t *bar, const struct reins_page *moving,
			     const struct reins_page *old)
{
	if (!moving->hide_status_bar) {
		lv_obj_move_foreground(bar);
	}
	if (!old->hide_status_bar) {
		/* If the new page hides it, this happens at the end. */
		lv_obj_set_hidden(bar, false);
	}
	init_layer(&transition.layers[2], bar);
}

static void end_status_bar(lv_obj_t *bar)
{
	lv_obj_set_hidden(bar, transition.page->hide_status_bar);
	lv_obj_move_background(bar);
}

/*
 * Functions for the backend
 */

int reins_lvgl_transition_init(lv_display_t *display)
{
	/* A page next to the display must not make the screen scroll. */
	lv_obj_set_scrollable(lv_display_get_screen_active(display), false);

	shield = lv_obj_create(lv_display_get_layer_top(display));
	if (shield == NULL) {
		return -ENOMEM;
	}
	lv_obj_remove_style_all(shield);
	lv_obj_set_size(shield, LV_PCT(100), LV_PCT(100));
	lv_obj_set_scrollable(shield, false);
	lv_obj_set_hidden(shield, true);

	return 0;
}

bool reins_lvgl_transition_has_memory(void)
{
	return reins_lvgl_has_blocks(MEMORY_BLOCKS, MEMORY_BLOCK_SIZE);
}

void reins_lvgl_transition_start(struct reins_lvgl_window *from, struct reins_lvgl_window *to,
				 enum reins_direction direction)
{
	bool forward = direction == REINS_DIRECTION_FORWARD;
	struct reins_lvgl_window *moving = forward ? to : from;
	struct reins_lvgl_window *still = forward ? from : to;
	lv_obj_t *bar = reins_lvgl_status_bar_obj();

	transition.running = true;
	transition.page = to->page;
	transition.layers[2].obj = NULL;

	init_layer(&transition.layers[0], moving->obj);
	init_layer(&transition.layers[1], still->obj);
	lv_obj_move_foreground(moving->obj);
	if (bar != NULL) {
		start_status_bar(bar, moving->page, from->page);
	}

	reins_lvgl_focus_roll(false);
	block_touch();
	start_animation(forward);
	k_timer_start(&timer, K_MSEC(CONFIG_REINS_TRANSITION_DURATION), K_NO_WAIT);
}

void reins_lvgl_transition_end(void)
{
	lv_obj_t *bar = reins_lvgl_status_bar_obj();

	if (!transition.running) {
		return;
	}

	(void)lv_anim_delete(&transition.layers[0], move);
	ARRAY_FOR_EACH_PTR(transition.layers, layer) {
		if (layer->obj != NULL) {
			lv_obj_remove_style(layer->obj, &layer->style, LV_PART_MAIN);
			lv_style_reset(&layer->style);
		}
	}
	if (bar != NULL) {
		end_status_bar(bar);
	}
	allow_touch();
	transition.running = false;
	reins_lvgl_focus_roll(false);
}

bool reins_lvgl_transition_is_running(void)
{
	return transition.running;
}
