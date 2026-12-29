/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Draws the visible dialog. It is on the top layer of the display, above the page and the
 * status bar, and below the object that takes the touches during a transition:
 *
 *    layer              permanent, so that its memory does not look like a leak of a page
 *     └ cover           takes all touches next to the dialog, and dims the page
 *        └ box          surface with a frame, in the middle
 *           ├ body      title, text and the answers of a choice, it scrolls
 *           └ buttons   of a message and of a confirmation
 *
 * The cover of a system dialog is as large as the display. The cover of the dialog of a page
 * leaves the status bar free, because its control also cancels the dialog.
 */

#include <errno.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/buckles/button_bar.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/dialog.h>
#include <bridle/reins/text.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* More widget memory than any single part of a dialog needs, and its texts, see Buckles */
#define PART_SIZE (sizeof(void *) > 4 ? 2048 : 1280)

/*
 * More widget memory than LVGL needs to draw, in addition to the widgets. It crashes if it
 * has none for that. The pages of the gallery need up to 1.5 KB on a 64-bit system.
 */
#define DRAW_BLOCKS     6
#define DRAW_BLOCK_SIZE (sizeof(void *) > 4 ? 512 : 320)

/* How much of the page a cover lets through, from 0 to 255 */
#define DIMMED 160

static lv_obj_t *layer;
static lv_obj_t *cover;
/* The box with its group for the focus, or nothing */
static struct reins_lvgl_window window;

/* Is there memory for one more part? Silent, because a system dialog tries it again. */
static bool has_part(void)
{
	/* A bit more than Buckles asks for, so that it does not log an error. */
	return reins_lvgl_has_blocks(1, PART_SIZE + 128);
}

static void clicked(lv_event_t *event)
{
	reins_backend_dialog_answer((intptr_t)lv_event_get_user_data(event));
}

/* The string of the caller, or the text that follows the language */
static bool add_label(lv_obj_t *parent, const char *string, const struct reins_text *text,
		      enum reins_lvgl_color_role color, const char *id)
{
	lv_obj_t *label;

	if (string == NULL && text == NULL) {
		return true;
	}
	if (!has_part()) {
		return false;
	}
	label = lv_label_create(parent);
	if (label == NULL) {
		return false;
	}

	/* The strings stay valid while the dialog is open, so LVGL does not have to copy. */
	if (text != NULL) {
		reins_lvgl_set_text(label, text);
	} else {
		lv_label_set_text_static(label, string);
	}
	lv_obj_set_width(label, LV_PCT(100));
	lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_style_text_color(label, reins_lvgl_color(color), 0);
	reins_lvgl_set_id(label, id);

	return true;
}

static bool add_answer(lv_obj_t *list, const char *title, const struct reins_text *text, int answer)
{
	const struct buckle_row row = {
		.title = title,
		.title_id = text,
		.clicked = clicked,
		.user_data = (void *)(intptr_t)answer,
	};

	return has_part() && buckle_list_add(list, &row) != NULL;
}

static bool add_answers(lv_obj_t *body, const struct reins_dialog_view *view)
{
	const struct reins_dialog *dialog = view->dialog;
	lv_obj_t *list;

	if (!has_part()) {
		return false;
	}
	list = buckle_list_create(body, "dialog-answers");
	if (list == NULL) {
		return false;
	}
	/* The body scrolls, not the list. */
	lv_obj_set_height(list, LV_SIZE_CONTENT);
	lv_obj_set_scrollable(list, false);

	for (size_t i = 0; i < dialog->answer_count; i++) {
		const bool follows = dialog->answer_ids != NULL;

		if (!add_answer(list, follows ? NULL : dialog->answers[i],
				follows ? dialog->answer_ids[i] : NULL, (int)i)) {
			return false;
		}
	}

	return !view->cancel ||
	       add_answer(list, NULL, &reins_dialog_cancel, REINS_DIALOG_CANCELLED);
}

/* The text of a button: of the caller, or the one of Reins if the caller has none */
static const struct reins_text *label_of(const struct reins_text *own, const char *string,
					 const struct reins_text *otherwise)
{
	if (own != NULL) {
		return own;
	}

	return string != NULL ? NULL : otherwise;
}

/* The one that changes nothing comes first, so it has the focus at the start. */
static bool add_buttons(lv_obj_t *box, const struct reins_dialog *dialog)
{
	const struct buckle_button ok = {
		.id = "dialog-ok",
		.title = dialog->yes,
		.title_id = label_of(dialog->yes_id, dialog->yes, &reins_dialog_ok),
		.clicked = clicked,
		.user_data = (void *)(intptr_t)REINS_DIALOG_OK,
	};
	const struct buckle_button both[] = {
		{
			.id = "dialog-no",
			.title = dialog->no,
			.title_id = label_of(dialog->no_id, dialog->no, &reins_dialog_no),
			.clicked = clicked,
			.user_data = (void *)(intptr_t)REINS_DIALOG_NO,
		},
		{
			.id = "dialog-yes",
			.title = dialog->yes,
			.title_id = label_of(dialog->yes_id, dialog->yes, &reins_dialog_yes),
			.clicked = clicked,
			.user_data = (void *)(intptr_t)REINS_DIALOG_YES,
		},
	};
	const struct buckle_button_bar bar = {
		.buttons = dialog->kind == REINS_DIALOG_CONFIRM ? both : &ok,
		.count = dialog->kind == REINS_DIALOG_CONFIRM ? ARRAY_SIZE(both) : 1,
	};

	/* A bar with its two buttons */
	return reins_lvgl_has_blocks(2, PART_SIZE + 128) &&
	       buckle_button_bar_create(box, &bar) != NULL;
}

/* A transparent column without padding, as tall as its content */
static lv_obj_t *add_column(lv_obj_t *parent)
{
	lv_obj_t *column = has_part() ? lv_obj_create(parent) : NULL;

	if (column == NULL) {
		return NULL;
	}
	lv_obj_remove_style_all(column);
	lv_obj_set_size(column, LV_PCT(100), LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);

	return column;
}

static bool fill(lv_obj_t *box, const struct reins_dialog_view *view)
{
	const struct reins_dialog *dialog = view->dialog;
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *body = add_column(box);
	bool titled;

	if (body == NULL) {
		return false;
	}
	/* Room for the frame around the active widget, which is outside of it */
	lv_obj_set_style_pad_all(body, space, 0);
	lv_obj_set_style_pad_row(body, space, 0);
	window.text = body;

	titled = dialog->title != NULL || dialog->title_id != NULL;
	if (!add_label(body, dialog->title, dialog->title_id, REINS_LVGL_COLOR_TEXT,
		       "dialog-title") ||
	    !add_label(body, dialog->text, dialog->text_id,
		       titled ? REINS_LVGL_COLOR_TEXT_MUTED : REINS_LVGL_COLOR_TEXT,
		       "dialog-text")) {
		return false;
	}

	return dialog->kind == REINS_DIALOG_CHOICE ? add_answers(body, view)
						   : add_buttons(box, dialog);
}

/* Everything that does not fit, scrolls in the body. */
static void limit_height(lv_obj_t *box)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	int32_t most;

	lv_obj_update_layout(box);
	most = lv_obj_get_height(cover) - 2 * space;
	if (lv_obj_get_height(box) > most) {
		lv_obj_set_height(box, most);
		lv_obj_set_flex_grow(window.text, 1);
		lv_obj_update_layout(box);
	}
}

static bool add_box(const struct reins_dialog_view *view)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *box;

	if (!has_part()) {
		return false;
	}
	box = lv_obj_create(cover);
	if (box == NULL) {
		return false;
	}
	window.obj = box;
	lv_obj_remove_style_all(box);
	lv_obj_set_style_bg_color(box, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
	lv_obj_set_style_text_color(box, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	/* The surface alone has too little contrast to the page. */
	lv_obj_set_style_border_color(box, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);
	lv_obj_set_style_border_width(box, 2, 0);
	lv_obj_set_style_radius(box, space, 0);
	lv_obj_set_style_pad_all(box, 2, 0);
	lv_obj_set_width(box, lv_obj_get_width(cover) - 2 * space);
	lv_obj_set_height(box, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_scrollable(box, false);
	lv_obj_center(box);
	reins_lvgl_set_id(box, "dialog");

	if (!fill(box, view)) {
		return false;
	}
	limit_height(box);

	return true;
}

/* The page, or the whole display */
static bool add_cover(bool system)
{
	lv_display_t *display = lv_obj_get_display(layer);
	lv_obj_t *bar = reins_lvgl_status_bar_obj();
	int32_t top = 0;

	if (!has_part()) {
		return false;
	}
	cover = lv_obj_create(layer);
	if (cover == NULL) {
		return false;
	}
	if (!system && bar != NULL && !lv_obj_is_hidden(bar)) {
		top = lv_obj_get_height(bar);
	}
	lv_obj_remove_style_all(cover);
	lv_obj_set_pos(cover, 0, top);
	lv_obj_set_size(cover, LV_PCT(100), lv_display_get_vertical_resolution(display) - top);
	lv_obj_set_scrollable(cover, false);
	if (IS_ENABLED(CONFIG_REINS_DIALOG_DIM)) {
		lv_obj_set_style_bg_color(cover, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND), 0);
		lv_obj_set_style_bg_opa(cover, DIMMED, 0);
	}
	lv_obj_update_layout(cover);

	return true;
}

/*
 * A finger that is on the display was not meant for what appears or comes back now. So
 * nothing happens until it touches again.
 */
static void release_fingers(void)
{
	lv_indev_t *indev = NULL;

	while ((indev = lv_indev_get_next(indev)) != NULL) {
		if (lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) {
			continue;
		}
		/* What has happened so far can still wait in a queue. It goes to the cover. */
		lv_indev_read(indev);
		lv_indev_reset(indev, NULL);
		if (lv_indev_get_state(indev) == LV_INDEV_STATE_PRESSED) {
			lv_indev_wait_release(indev);
		}
	}
}

#ifdef CONFIG_REINS_LVGL_DIALOG_EFFECTS

/* The dialog is plain, because there was not enough memory for the effects. */
static bool effects_missing;

/* LVGL allocates this in one piece while it draws a shadow, for one corner of the box. */
static size_t shadow_size(lv_obj_t *box)
{
	int32_t width = lv_obj_get_style_shadow_width(box, LV_PART_MAIN);
	int32_t spread = lv_obj_get_style_shadow_spread(box, LV_PART_MAIN);
	int32_t short_side = MIN(lv_obj_get_width(box), lv_obj_get_height(box)) + 2 * spread;
	/* LVGL limits the radius in the same way. */
	int32_t radius = MIN(lv_obj_get_style_radius(box, LV_PART_MAIN), short_side / 2);
	int32_t corner = width + radius;

	return width > 0 ? corner * corner * sizeof(uint16_t) : 0;
}

/* False if the box has effects now, but there is not enough memory to draw them */
static bool add_effects(void)
{
	void *shadow = NULL;
	size_t size;
	bool enough;

	if (reins_lvgl_theme.dialog == NULL) {
		return true;
	}
	if (!has_part()) {
		/* The plain dialog is complete, so it can stay. */
		effects_missing = true;
		return true;
	}
	reins_lvgl_theme.dialog(cover, window.obj);

	size = shadow_size(window.obj);
	if (size > 0) {
		shadow = lv_malloc(size);
		if (shadow == NULL) {
			return false;
		}
	}
	/* LVGL needs the rest at the same time. */
	enough = reins_lvgl_has_blocks(DRAW_BLOCKS, DRAW_BLOCK_SIZE);
	lv_free(shadow);

	return enough;
}

#else

static bool add_effects(void)
{
	return true;
}

#endif /* CONFIG_REINS_LVGL_DIALOG_EFFECTS */

/*
 * Build the whole dialog while the layer is hidden. False if there is not enough memory,
 * then nothing is left and nothing has to be drawn again. LVGL would need memory for that.
 */
static bool build_with(const struct reins_dialog_view *view, bool effects)
{
	/* Of the visible page, or of a new page that opens a dialog in its open() */
	lv_group_t *page_group = lv_group_get_default();
	bool complete;

	window = (struct reins_lvgl_window){0};
	if (!add_cover(view->system)) {
		return false;
	}
	/* The widgets of the dialog join its group. */
	if (reins_lvgl_focus_create(&window) != 0) {
		lv_obj_delete(cover);
		return false;
	}
	complete = add_box(view) && reins_lvgl_has_blocks(DRAW_BLOCKS, DRAW_BLOCK_SIZE) &&
		   (!effects || add_effects());
	/* New widgets belong to the page again. */
	lv_group_set_default(page_group);
	if (!complete) {
		lv_group_delete(window.group);
		lv_obj_delete(cover);
		window = (struct reins_lvgl_window){0};
	}

	return complete;
}

#ifdef CONFIG_REINS_LVGL_DIALOG_EFFECTS

/* A dialog without effects is better than none. */
static bool build(const struct reins_dialog_view *view)
{
	effects_missing = false;
	if (build_with(view, true)) {
		return true;
	}
	effects_missing = true;

	return build_with(view, false);
}

static void warn_if_plain(void)
{
	if (effects_missing) {
		LOG_WRN("Not enough widget memory for the effects of the dialog, "
			"increase CONFIG_LV_Z_MEM_POOL_SIZE");
	}
}

#else

static bool build(const struct reins_dialog_view *view)
{
	return build_with(view, false);
}

static void warn_if_plain(void)
{
}

#endif /* CONFIG_REINS_LVGL_DIALOG_EFFECTS */

static void destroy(void)
{
	lv_group_delete(window.group);
	lv_obj_delete(cover);
	window = (struct reins_lvgl_window){0};
}

int reins_lvgl_dialog_init(lv_display_t *display)
{
	lv_obj_t *first;

	layer = lv_obj_create(lv_display_get_layer_top(display));
	if (layer == NULL) {
		return -ENOMEM;
	}
	lv_obj_remove_style_all(layer);
	lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
	lv_obj_set_clickable(layer, false);
	lv_obj_set_scrollable(layer, false);
	lv_obj_set_hidden(layer, true);

	/* LVGL allocates some memory with the first child and keeps it. Do that now. */
	first = lv_obj_create(layer);
	if (first == NULL) {
		return -ENOMEM;
	}
	lv_obj_delete(first);

	return 0;
}

bool reins_lvgl_dialog_show(const struct reins_dialog_view *view)
{
	reins_lvgl_memory_dialog_create();
	if (!build(view)) {
		return false;
	}
	/* Here, and not in build(), so that a dialog that waits does not repeat it. */
	warn_if_plain();
	/* A touch that waits goes to the cover, not to a button that the user has not seen. */
	lv_obj_set_hidden(window.obj, true);
	lv_obj_set_hidden(layer, false);
	lv_obj_update_layout(cover);
	release_fingers();
	lv_obj_set_hidden(window.obj, false);
	reins_lvgl_focus_dialog_show(&window, view->focus);
	reins_lvgl_memory_dialog_created();
	/* Reins drops the actions that have waited, so the user has to see the dialog now. */
	lv_refr_now(lv_obj_get_display(layer));

	return true;
}

void reins_lvgl_dialog_hide(void)
{
	reins_lvgl_focus_dialog_hide();
	lv_group_delete(window.group);
	/* The box goes first, so that a waiting touch cannot answer any more. */
	lv_obj_delete(window.obj);
	release_fingers();
	lv_obj_delete(cover);
	lv_obj_set_hidden(layer, true);
	window = (struct reins_lvgl_window){0};
	reins_lvgl_memory_dialog_deleted();
}

uint16_t reins_lvgl_dialog_focus_get(void)
{
	return reins_lvgl_focus_get(&window);
}

bool reins_lvgl_dialog_fits(const struct reins_dialog_view *view)
{
	/* The layer stays hidden, so nobody sees this. */
	if (!build(view)) {
		return false;
	}
	destroy();

	return true;
}

void reins_lvgl_dialog_relayout(void)
{
	if (window.obj == NULL) {
		return;
	}

	/* As in add_box(), so that the box fits to the new texts. */
	lv_obj_set_flex_grow(window.text, 0);
	lv_obj_set_height(window.obj, LV_SIZE_CONTENT);
	limit_height(window.obj);
}

lv_obj_t *reins_lvgl_dialog_obj(void)
{
	return window.obj;
}
