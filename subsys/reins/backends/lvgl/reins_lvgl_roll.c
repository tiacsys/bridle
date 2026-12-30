/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Moves texts that are too long to their end and back.
 *
 * This works for each label of one line that ends with dots and belongs to an element, so an
 * element that can have the focus. While a label rolls, it has an animation of Reins, which is
 * also the mark that it rolls. So there is no list of labels, and it does not matter when a page
 * deletes one.
 *
 * LVGL can roll texts itself, but it starts to wait again each time that a text or a size
 * changes. So a text next to a live value would never move.
 */

#include <string.h>

#include <lvgl.h>
/* For the place and the size of a text. LVGL can change this header at any time. */
#include <lvgl_private.h>

#include "reins_lvgl_internal.h"

/*
 * In milliseconds. The user reads the start of the text before it moves, and its end. A text that
 * goes on waits twice as long, because it waits before and after it turns.
 */
#define WAIT 700

/* In pixels per second, and the limits for one way in milliseconds */
#define SPEED        40
#define MIN_DURATION 300
#define MAX_DURATION 10000

/* The animation goes from 0 to this, and back. */
#define PROGRESS_END 1024

/* What reins_lvgl_roll_update() needs to decide about each label */
struct update {
	/* What gets the actions, or NULL if nothing must roll now */
	const lv_obj_t *root;
	bool focused;
	bool opened;
};

enum motion {
	/* The text ends with dots. */
	STILL,
	/* On a page that has just opened */
	ONCE,
	/* In the element with the focus */
	FOCUSED,
};

/* How many pixels of the text do not fit? */
static int32_t hidden_width(const lv_obj_t *label)
{
	return MAX(0, ((const lv_label_t *)label)->text_size.x - lv_obj_get_content_width(label));
}

/*
 * The element with the focus if its text has rolled often enough, or NULL. If the page deletes it,
 * a new one can get the same address, so this has to become NULL.
 */
static const lv_obj_t *rested;

static void stop(lv_obj_t *label);
static void rolled_once(lv_anim_t *anim);
static lv_obj_t *element_of(const lv_obj_t *label);
static enum motion motion_of(const lv_obj_t *label);

static bool is_hidden(const lv_obj_t *obj)
{
	while (obj != NULL && !lv_obj_is_hidden(obj)) {
		obj = lv_obj_get_parent(obj);
	}

	return obj != NULL;
}

/* LVGL calls this in each step. The width of the text can change at any time. */
static void move(void *obj, int32_t value)
{
	lv_label_t *label = obj;
	const lv_anim_t *anim = lv_anim_get(obj, move);
	int32_t way = anim->duration - 2 * WAIT;
	int32_t time = CLAMP(value * anim->duration / PROGRESS_END - WAIT, 0, way);
	int32_t hidden = hidden_width(obj);
	int32_t x = -hidden * time / way;

	/* The page can disable or hide the element while its text moves. */
	if (is_hidden(obj) || !reins_lvgl_can_roll(obj)) {
		stop(obj);
		return;
	}

	/* LVGL aligns a text that is too long at its middle or its end, not at its start. */
	switch (lv_obj_get_style_text_align(obj, LV_PART_MAIN)) {
	case LV_TEXT_ALIGN_CENTER:
		x += hidden / 2;
		break;
	case LV_TEXT_ALIGN_RIGHT:
		x += hidden;
		break;
	default:
		break;
	}

	if (label->offset.x != x) {
		label->offset.x = x;
		lv_obj_invalidate(obj);
	}
}

static uint32_t duration_of(const lv_obj_t *label)
{
	return CLAMP(hidden_width(label) * MSEC_PER_SEC / SPEED, MIN_DURATION, MAX_DURATION) +
	       2 * WAIT;
}

/* The text turns, or starts again. */
static void turned(lv_anim_t *anim)
{
	uint32_t duration = duration_of(anim->var);

	lv_anim_set_duration(anim, duration);
	lv_anim_set_reverse_duration(anim, duration);
	/* A text that fits does not move, so its rounds do not count. The page can change it. */
	if (motion_of(anim->var) == FOCUSED && CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS > 0 &&
	    hidden_width(anim->var) == 0) {
		lv_anim_set_repeat_count(anim, CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS);
	}
}

static enum motion motion_of(const lv_obj_t *label)
{
	/* LVGL only compares the pointer. */
	const lv_anim_t *anim = lv_anim_get((void *)label, move);

	if (anim == NULL) {
		return STILL;
	}

	return anim->completed_cb == rolled_once ? ONCE : FOCUSED;
}

static void stop(lv_obj_t *label)
{
	(void)lv_anim_delete(label, move);
	/* This also moves the text back to its start. */
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
}

static void rolled_once(lv_anim_t *anim)
{
	stop(anim->var);
}

static void element_deleted(lv_event_t *event)
{
	if (lv_event_get_current_target_obj(event) == rested) {
		rested = NULL;
	}
}

/* The text of the element with the focus has made all its rounds. */
static void rolled_enough(lv_anim_t *anim)
{
	lv_obj_t *element = element_of(anim->var);

	stop(anim->var);
	lv_obj_remove_event_cb(element, element_deleted);
	if (lv_obj_add_event_cb(element, element_deleted, LV_EVENT_DELETE, NULL) != NULL) {
		rested = element;
	}
}

static void start(lv_obj_t *label, enum motion motion)
{
	const uint32_t rounds = CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS;
	lv_anim_t anim;

	/* The dots are good enough if there is little memory. LVGL also needs some to draw. */
	if (!reins_lvgl_has_blocks(REINS_LVGL_DRAW_BLOCKS + 1, REINS_LVGL_DRAW_BLOCK_SIZE)) {
		return;
	}

	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
	/* The width of the whole text is only known after that. */
	lv_obj_update_layout(label);

	lv_anim_init(&anim);
	lv_anim_set_var(&anim, label);
	lv_anim_set_exec_cb(&anim, move);
	lv_anim_set_start_cb(&anim, turned);
	lv_anim_set_values(&anim, 0, PROGRESS_END);
	lv_anim_set_duration(&anim, duration_of(label));
	lv_anim_set_reverse_duration(&anim, duration_of(label));
	if (motion == FOCUSED) {
		lv_anim_set_repeat_count(&anim, rounds > 0 ? rounds : LV_ANIM_REPEAT_INFINITE);
		lv_anim_set_completed_cb(&anim, rolled_enough);
	} else {
		lv_anim_set_completed_cb(&anim, rolled_once);
	}
	if (lv_anim_start(&anim) == NULL) {
		stop(label);
	}
}

/* The element that a label belongs to, or NULL */
static lv_obj_t *element_of(const lv_obj_t *label)
{
	lv_obj_t *obj = lv_obj_get_parent(label);

	while (obj != NULL && lv_obj_get_group(obj) == NULL) {
		obj = lv_obj_get_parent(obj);
	}

	return obj;
}

static bool is_inside(const lv_obj_t *obj, const lv_obj_t *root)
{
	while (obj != NULL && obj != root) {
		obj = lv_obj_get_parent(obj);
	}

	return obj != NULL;
}

/* With a blur, LVGL draws the whole page again for each step of a text. */
static bool is_blurred(const lv_obj_t *root)
{
	return root == reins_lvgl_dialog_obj() &&
	       lv_obj_get_style_blur_radius(lv_obj_get_parent(root), LV_PART_MAIN) > 0;
}

/* LVGL shows several lines as one line while it moves the text, so those keep their dots. */
static bool has_one_line(const lv_obj_t *label)
{
	const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);

	return lv_obj_get_content_height(label) < 2 * lv_font_get_line_height(font);
}

/* The text is too long. LVGL also sets this for a constant text, which does not get dots. */
static bool is_shortened(const lv_obj_t *label)
{
	return ((const lv_label_t *)label)->dot_begin != UINT32_MAX;
}

void reins_lvgl_swap_dots(lv_obj_t *obj)
{
	lv_label_t *label = (lv_label_t *)obj;

	if (!is_shortened(obj)) {
		return;
	}
	/* LVGL cannot write dots into a constant text. It is complete, but the user sees less. */
	if (label->static_txt) {
		return;
	}
	/* LVGL replaces so many bytes, and the text is always long enough for it. */
	ARRAY_FOR_EACH_PTR(label->dot, saved) {
		char *shown = &label->text[label->dot_begin + (saved - label->dot)];
		char letter = *shown;

		*shown = *saved;
		*saved = letter;
	}
}

bool reins_lvgl_is_rolling(lv_obj_t *obj)
{
	return lv_obj_check_type(obj, &lv_label_class) && motion_of(obj) != STILL;
}

bool reins_lvgl_can_roll(const lv_obj_t *label)
{
	const lv_obj_t *element = element_of(label);
	const lv_obj_t *dialog = reins_lvgl_dialog_obj();

	if (element == NULL || lv_obj_has_state(element, LV_STATE_DISABLED)) {
		return false;
	}
	if (dialog != NULL && is_inside(label, dialog) && is_blurred(dialog)) {
		return false;
	}

	return motion_of(label) != STILL ||
	       (lv_label_get_long_mode(label) == LV_LABEL_LONG_MODE_DOTS && has_one_line(label));
}

/* How this label has to roll from now on */
static enum motion wanted(lv_obj_t *label, const struct update *update)
{
	if (update->root == NULL || !is_inside(label, update->root) || is_hidden(label) ||
	    !reins_lvgl_can_roll(label)) {
		return STILL;
	}
	if (update->focused) {
		if (!lv_obj_has_state(element_of(label), LV_STATE_FOCUS_KEY)) {
			return STILL;
		}
		/* Another text of the same element can still have a way to go. */
		if (element_of(label) == rested) {
			return motion_of(label);
		}
		/* Also a text that fits now, because the page can change it. */
		return FOCUSED;
	}
	/* If a dialog or a transition stops a text, it does not start again. */
	if (motion_of(label) == ONCE ||
	    (update->opened && lv_obj_is_visible(label) && is_shortened(label))) {
		return ONCE;
	}

	return STILL;
}

static lv_obj_tree_walk_res_t update_label(lv_obj_t *obj, void *user_data)
{
	if (lv_obj_check_type(obj, &lv_label_class)) {
		enum motion now = motion_of(obj);
		enum motion next = wanted(obj, user_data);

		if (now != next && now != STILL) {
			stop(obj);
		}
		if (now != next && next != STILL) {
			start(obj, next);
		}
	}

	return LV_OBJ_TREE_WALK_NEXT;
}

void reins_lvgl_roll_update(const struct reins_lvgl_window *window, bool focused, bool opened)
{
	struct update update = {.focused = focused, .opened = opened};

	if (window != NULL && !reins_lvgl_transition_is_running() && !is_blurred(window->obj)) {
		update.root = window->obj;
		/* The dots and the height of a new label are only known after that. */
		lv_obj_update_layout(window->obj);
	}
	if (opened || !focused || window == NULL || rested != lv_group_get_focused(window->group)) {
		rested = NULL;
	}
	/* All screens and layers, because the last text can be on another page */
	lv_obj_tree_walk(NULL, update_label, &update);
}
