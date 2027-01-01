/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Tells the shell commands what the user sees. This looks at the whole screen and not
 * only at the container of the page, because LVGL puts some things next to it, such
 * as the open list of a dropdown. While a dialog is visible, it only looks at the dialog.
 */

#include <lvgl.h>

#include <bridle/reins/backend.h>

#include "reins_lvgl_internal.h"

/* Longer choices are cut off. */
#define CHOICE_SIZE 64

/*
 * An endless animation does not count, for example that of a spinner, and also a text that rolls.
 * The label has the whole text in the meantime.
 */
static bool is_moving(lv_obj_t *obj)
{
	const lv_anim_t *anim = lv_anim_get(obj, NULL);

	return anim != NULL && !reins_lvgl_is_rolling(obj) &&
	       lv_anim_get_repeat_count(anim) != LV_ANIM_REPEAT_INFINITE;
}

/* Does anything move below this widget, or on it? A bar that glides is not a part of the answer. */
static bool look(lv_obj_t *root, bool *gliding)
{
	for (lv_obj_t *obj = root; obj != NULL; obj = reins_lvgl_next_in_tree(obj, root)) {
		if (is_moving(obj)) {
			return true;
		}
		*gliding = *gliding || reins_lvgl_is_gliding(obj);
	}

	return false;
}

bool reins_lvgl_settle(void)
{
	lv_display_t *display = lv_display_get_default();
	bool gliding = false;
	bool moving;

	lv_refr_now(display);

	moving = look(lv_display_get_screen_active(display), &gliding) ||
		 look(reins_lvgl_dialog_obj(), &gliding);

	/* The time to wait for a bar starts when nothing else moves. */
	return !reins_lvgl_wait_for_glide(gliding && !moving) && !moving &&
	       !reins_lvgl_assets_are_loading();
}

static bool is_label(const lv_obj_t *obj)
{
	return lv_obj_check_type(obj, &lv_label_class);
}

/* The widget that a label belongs to, for example its button, or NULL */
static const lv_obj_t *owner(const lv_obj_t *label)
{
	const lv_obj_t *obj = lv_obj_get_parent(label);

	while (obj != NULL && lv_obj_get_group(obj) == NULL) {
		obj = lv_obj_get_parent(obj);
	}

	return obj;
}

static const char *id_of(const lv_obj_t *obj)
{
#ifdef CONFIG_REINS_ELEMENT_IDS
	return lv_obj_get_name(obj);
#else
	ARG_UNUSED(obj);

	return NULL;
#endif
}

/* The first label inside a widget is its name, or NULL. The second one can be its detail. */
static lv_obj_t *find_label(const lv_obj_t *widget, int number)
{
	lv_obj_t *root = (lv_obj_t *)widget;

	for (lv_obj_t *obj = root; obj != NULL; obj = reins_lvgl_next_in_tree(obj, root)) {
		if (obj != root && is_label(obj) && owner(obj) == widget && --number == 0) {
			return obj;
		}
	}

	return NULL;
}

/*
 * A text that can roll shows its dots only for a while. So a story always gets the whole text.
 * Call it again after the text was used.
 */
static void swap_dots(lv_obj_t *label, lv_obj_t *detail)
{
	if (label != NULL) {
		reins_lvgl_swap_dots(label);
	}
	if (detail != NULL) {
		reins_lvgl_swap_dots(detail);
	}
}

static lv_obj_t *name_label(const lv_obj_t *widget)
{
	return find_label(widget, 1);
}

/* A label with an id is an element of its own. */
static lv_obj_t *detail_label(const lv_obj_t *widget)
{
	lv_obj_t *label = find_label(widget, 2);

	return label != NULL && id_of(label) == NULL ? label : NULL;
}

static void find_kind(lv_obj_t *obj, struct reins_element *element, char *choice)
{
#if LV_USE_SWITCH
	if (lv_obj_check_type(obj, &lv_switch_class)) {
		element->kind = REINS_ELEMENT_SWITCH;
		element->value = lv_obj_has_state(obj, LV_STATE_CHECKED);
		return;
	}
#endif
#if LV_USE_CHECKBOX
	if (lv_obj_check_type(obj, &lv_checkbox_class)) {
		element->kind = REINS_ELEMENT_SWITCH;
		element->value = lv_obj_has_state(obj, LV_STATE_CHECKED);
		element->text = lv_checkbox_get_text(obj);
		return;
	}
#endif
#if LV_USE_DROPDOWN
	if (lv_obj_check_type(obj, &lv_dropdown_class)) {
		element->kind = REINS_ELEMENT_CHOICE;
		lv_dropdown_get_selected_str(obj, choice, CHOICE_SIZE);
		element->text = choice;
		return;
	}
#endif
#if LV_USE_BAR
	/* This includes the slider. */
	if (lv_obj_has_class(obj, &lv_bar_class)) {
		element->kind = REINS_ELEMENT_VALUE;
		element->value = lv_bar_get_value(obj);
		return;
	}
#endif
#if LV_USE_ARC
	if (lv_obj_check_type(obj, &lv_arc_class)) {
		element->kind = REINS_ELEMENT_VALUE;
		element->value = lv_arc_get_value(obj);
		return;
	}
#endif
#if LV_USE_SPINBOX
	if (lv_obj_check_type(obj, &lv_spinbox_class)) {
		element->kind = REINS_ELEMENT_VALUE;
		element->value = lv_spinbox_get_value(obj);
		return;
	}
#endif
#if LV_USE_BUTTON
	if (lv_obj_check_type(obj, &lv_button_class)) {
		element->kind = REINS_ELEMENT_BUTTON;
		return;
	}
#endif
	element->kind = REINS_ELEMENT_OTHER;
}

void reins_lvgl_describe(reins_element_cb_t callback, void *user_data)
{
	lv_obj_t *screen = lv_display_get_screen_active(lv_display_get_default());

	if (reins_lvgl_dialog_obj() != NULL) {
		screen = reins_lvgl_dialog_obj();
	}

	for (lv_obj_t *obj = screen; obj != NULL; obj = reins_lvgl_next_in_tree(obj, screen)) {
		struct reins_element element = {0};
		lv_obj_t *label = NULL;
		lv_obj_t *detail = NULL;
		char choice[CHOICE_SIZE];

		if (!lv_obj_is_visible(obj)) {
			continue;
		}

		if (is_label(obj)) {
			const lv_obj_t *widget = owner(obj);

			if (widget != NULL &&
			    (name_label(widget) == obj || detail_label(widget) == obj)) {
				/* Already reported with the widget */
				continue;
			}
			label = obj;
			element.id = id_of(obj);
			element.kind = REINS_ELEMENT_TEXT;
			element.text = lv_label_get_text(obj);
		} else {
			label = name_label(obj);
			detail = detail_label(obj);
			element.id = id_of(obj);
			find_kind(obj, &element, choice);
			if (element.kind == REINS_ELEMENT_OTHER && element.id == NULL &&
			    lv_obj_get_group(obj) == NULL) {
				/* Only a container or a decoration */
				continue;
			}
			if (element.text == NULL && label != NULL) {
				element.text = lv_label_get_text(label);
			}
			if (detail != NULL) {
				element.detail = lv_label_get_text(detail);
			}
		}

		/* Without a group, a page has only given it the look of a state. */
		if (lv_obj_get_group(obj) != NULL) {
			element.usable = !lv_obj_has_state(obj, LV_STATE_DISABLED);
			element.focused = lv_obj_has_state(obj, LV_STATE_FOCUS_KEY);
			element.editing = lv_obj_has_state(obj, LV_STATE_EDITED);
		}
		swap_dots(label, detail);
		callback(&element, user_data);
		swap_dots(label, detail);
	}
}
