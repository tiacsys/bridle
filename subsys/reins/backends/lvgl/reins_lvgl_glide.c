/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Moves bars to their new value.
 *
 * A page sets a value as always, and does not know about this. Before LVGL draws, Reins compares
 * the value of the bar with what the user sees, and lets LVGL move from there to the value. LVGL
 * itself cannot go on from the middle, it would first jump to the end.
 */

#include <lvgl.h>
/* For the place of a bar that moves. LVGL can change this header at any time. */
#include <lvgl_private.h>

#include "reins_lvgl_internal.h"

/* A bar has drawn its last step after this time, in milliseconds. */
#define DRAW_TIME 100

/* More widget memory than a bar needs to glide, for its events and the style */
#define GLIDE_BLOCKS     2
#define GLIDE_BLOCK_SIZE (sizeof(void *) > 4 ? 256 : 160)

/* What the user sees of a bar */
struct glide {
	lv_obj_t *obj;
	/* The value that the bar has, or moves to */
	int32_t value;
	/* What LVGL has drawn last */
	int32_t shown;
	int32_t min;
	int32_t max;
	bool drawn;
};

static const lv_style_const_prop_t properties[] = {
	LV_STYLE_CONST_ANIM_DURATION(CONFIG_REINS_LVGL_BAR_GLIDE_DURATION),
	LV_STYLE_CONST_PROPS_END,
};
static LV_STYLE_CONST_INIT(style, properties);

/* LVGL changes this from 0 to 256 while the bar moves. Otherwise it is negative. */
static bool is_moving(const lv_bar_t *bar)
{
	return bar->cur_value_anim.anim_state >= 0;
}

/* Show the value at once. */
static void stop(lv_bar_t *bar)
{
	(void)lv_anim_delete(&bar->cur_value_anim, NULL);
	bar->cur_value_anim.anim_state = -1;
	lv_obj_invalidate((lv_obj_t *)bar);
}

bool reins_lvgl_is_gliding(const lv_obj_t *obj)
{
	return lv_obj_check_type(obj, &lv_bar_class) && is_moving((const lv_bar_t *)obj);
}

bool reins_lvgl_wait_for_glide(bool gliding)
{
	static bool waiting;
	static uint32_t start;

	if (!gliding) {
		waiting = false;
		return false;
	}
	if (!waiting) {
		waiting = true;
		start = lv_tick_get();
	}
	waiting = lv_tick_elaps(start) < CONFIG_REINS_LVGL_BAR_GLIDE_DURATION + DRAW_TIME;

	return waiting;
}

static void drawn(lv_event_t *event)
{
	struct glide *glide = lv_event_get_user_data(event);
	const lv_bar_t *bar = (const lv_bar_t *)glide->obj;
	const lv_bar_anim_t *anim = &bar->cur_value_anim;

	glide->shown = is_moving(bar)
			       ? lv_map(anim->anim_state, 0, 256, anim->anim_start, anim->anim_end)
			       : bar->cur_value;
	glide->drawn = true;
}

static bool may_glide(const struct glide *glide)
{
	/* With another range, the last value is at another place. */
	return glide->drawn && glide->min == lv_bar_get_min_value(glide->obj) &&
	       glide->max == lv_bar_get_max_value(glide->obj) && lv_obj_is_visible(glide->obj) &&
	       !reins_lvgl_transition_is_running() && reins_lvgl_dialog_obj() == NULL;
}

/* LVGL is about to draw. */
static void refresh(lv_event_t *event)
{
	struct glide *glide = lv_event_get_user_data(event);
	int32_t value = lv_bar_get_value(glide->obj);

	if (!may_glide(glide)) {
		if (is_moving((lv_bar_t *)glide->obj)) {
			stop((lv_bar_t *)glide->obj);
		}
	} else if (value != glide->value && value != glide->shown &&
		   reins_lvgl_has_blocks(REINS_LVGL_DRAW_BLOCKS + 1, REINS_LVGL_DRAW_BLOCK_SIZE)) {
		lv_bar_set_value(glide->obj, glide->shown, LV_ANIM_OFF);
		lv_bar_set_value(glide->obj, value, LV_ANIM_ON);
	}
	glide->value = value;
	glide->min = lv_bar_get_min_value(glide->obj);
	glide->max = lv_bar_get_max_value(glide->obj);
}

static void deleted(lv_event_t *event)
{
	struct glide *glide = lv_event_get_user_data(event);

	(void)lv_display_remove_event_cb_with_user_data(lv_obj_get_display(glide->obj), refresh,
							glide);
	lv_free(glide);
}

void reins_lvgl_glide_add(lv_obj_t *obj)
{
	struct glide *glide;

	/* A slider is a bar, too, but its knob has to stay below the finger. */
	if (!lv_obj_check_type(obj, &lv_bar_class)) {
		return;
	}
	/* LVGL does not check all of its allocations. Without memory, the bar jumps. */
	if (!reins_lvgl_has_blocks(GLIDE_BLOCKS, GLIDE_BLOCK_SIZE)) {
		return;
	}
	glide = lv_malloc_zeroed(sizeof(*glide));
	if (glide == NULL) {
		return;
	}
	glide->obj = obj;
	if (lv_obj_add_event_cb(obj, deleted, LV_EVENT_DELETE, glide) == NULL) {
		lv_free(glide);
		return;
	}
	(void)lv_obj_add_event_cb(obj, drawn, LV_EVENT_DRAW_MAIN_END, glide);
	lv_display_add_event_cb(lv_obj_get_display(obj), refresh, LV_EVENT_REFR_START, glide);
	lv_obj_add_style(obj, &style, LV_PART_MAIN);
}
