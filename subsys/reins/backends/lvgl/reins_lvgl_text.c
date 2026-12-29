/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Labels that follow the language. Each of them knows its text, so a change of the language
 * only sets their strings again. The page, its widgets, the focus and a dialog stay as they are.
 */

#include <string.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/text.h>

#include "reins_lvgl_internal.h"

static void show(lv_obj_t *label, const struct reins_text *text)
{
	const char *string = reins_text(text);

	/*
	 * LVGL writes the dots into the text, so it needs a copy of a constant one. A text that
	 * rolls gets its dots back later.
	 */
	if (lv_label_get_long_mode(label) != LV_LABEL_LONG_MODE_DOTS &&
	    !reins_lvgl_is_rolling(label)) {
		lv_label_set_text_static(label, string);
	} else if (reins_lvgl_has_memory(strlen(string) + 1)) {
		/* LVGL would delete the old text first. */
		lv_label_set_text(label, string);
	}
}

#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE

/* The event of LVGL that says that the language has changed, or 0 before the first label */
static uint32_t language_event;

static void follow(lv_event_t *event)
{
	show(lv_event_get_current_target_obj(event), lv_event_get_user_data(event));
}

static lv_obj_tree_walk_res_t send(lv_obj_t *obj, void *user_data)
{
	ARG_UNUSED(user_data);

	(void)lv_obj_send_event(obj, language_event, NULL);

	return LV_OBJ_TREE_WALK_NEXT;
}

void reins_lvgl_language_changed(void)
{
	/* Without a label, there is no event, and 0 would mean all events. */
	if (language_event != 0) {
		/* All screens and layers, so also the pages and the dialog */
		lv_obj_tree_walk(NULL, send, NULL);
	}
	reins_lvgl_dialog_relayout();
}

#endif /* CONFIG_REINS_LANGUAGE_SWITCHABLE */

void reins_lvgl_set_text(lv_obj_t *label, const struct reins_text *text)
{
#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
	(void)lv_obj_remove_event_cb(label, follow);
#endif
	if (text == NULL) {
		return;
	}

	show(label, text);
#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
	if (language_event == 0) {
		language_event = lv_event_register_id();
	}
	(void)lv_obj_add_event_cb(label, follow, language_event, (void *)text);
#endif
}
