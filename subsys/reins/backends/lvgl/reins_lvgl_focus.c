/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Focus and actions. Each page has a group, the list of its widgets that can have
 * the focus. LVGL adds new widgets to the default group.
 *
 * Reins moves the focus itself, and follows the tree of widgets instead of the
 * group. So widgets that a page adds later are in the right place, and widgets
 * that belong together, because they are in the same container, stay together.
 * While the user edits a widget, the actions go to
 * that widget as keys.
 *
 * Touch goes directly to LVGL. Reins only listens, to hide the focus. What a
 * visible focus looks like is up to the theme, see LV_STATE_FOCUS_KEY.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backend.h>

#include "reins_lvgl_internal.h"

/*
 * An input device that does not exist in hardware, for select and for steps of a
 * value. LVGL calls this type an encoder, but it has nothing to do with the
 * hardware of the product: it is the only type with which the widgets of LVGL know
 * that a value is edited. For example, a slider then ends editing with select,
 * and a spinbox takes a step as a change of its value.
 *
 * Its group is the one of the visible page.
 */
static lv_indev_t *editor;
static lv_indev_data_t editor_data;

/* The visible page, or NULL */
static struct reins_lvgl_window *current;
/* The visible dialog, or NULL. It gets the actions instead of the page. */
#ifdef CONFIG_REINS_DIALOG
static struct reins_lvgl_window *dialog;
#else
static struct reins_lvgl_window *const dialog;
#endif

/* The user moves the focus with an input device, so it has to be visible. */
static bool focus_visible;

static void read_editor(lv_indev_t *indev, lv_indev_data_t *data)
{
	ARG_UNUSED(indev);

	data->key = LV_KEY_ENTER;
	data->state = editor_data.state;
	data->enc_diff = editor_data.enc_diff;
}

static void step(int16_t steps)
{
	editor_data = (lv_indev_data_t){.enc_diff = steps};
	lv_indev_read(editor);
}

static void press(void)
{
	editor_data = (lv_indev_data_t){.state = LV_INDEV_STATE_PRESSED};
	lv_indev_read(editor);
	editor_data = (lv_indev_data_t){.state = LV_INDEV_STATE_RELEASED};
	lv_indev_read(editor);
}

static struct reins_lvgl_window *active(void)
{
	return dialog != NULL ? dialog : current;
}

#ifdef CONFIG_REINS_LVGL_TEXT_ROLL

/* The focus or the window has changed, so other texts have to roll. */
static bool roll_changed;
/* The user has not seen the page or the dialog yet. */
static bool page_new;
static bool dialog_new;

void reins_lvgl_focus_roll(bool opened)
{
	roll_changed = true;
	page_new = page_new || opened;
}

/*
 * LVGL is about to draw. Before that, a page can still change. For example, LVGL gives the focus
 * to a new row before the row has its label.
 */
static void update_roll(lv_event_t *event)
{
	bool *is_new = dialog != NULL ? &dialog_new : &page_new;

	ARG_UNUSED(event);

	if (!roll_changed) {
		return;
	}
	roll_changed = false;
	reins_lvgl_roll_update(active(), focus_visible, *is_new);
	if (!reins_lvgl_transition_is_running()) {
		*is_new = false;
	}
}

#endif /* CONFIG_REINS_LVGL_TEXT_ROLL */

/*
 * Visibility of the focus
 */

static void update_focus(lv_group_t *group)
{
	lv_obj_t *obj = lv_group_get_focused(group);

	if (obj == NULL) {
		return;
	}

	if (focus_visible) {
		lv_obj_add_state(obj, LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY);
	} else {
		lv_obj_remove_state(obj, LV_STATE_FOCUS_KEY);
	}
	reins_lvgl_focus_roll(false);
}

static void touched(lv_event_t *event)
{
	ARG_UNUSED(event);

	if (reins_lvgl_transition_is_running()) {
		return;
	}

	focus_visible = false;
	if (active() != NULL) {
		lv_group_set_editing(active()->group, false);
		update_focus(active()->group);
	}
}

/*
 * Order of the widgets
 */

/*
 * A disabled or hidden widget cannot have the focus. The container of the page does
 * not count, it is still hidden while the page opens.
 */
static bool is_usable(const lv_obj_t *obj, const lv_obj_t *container)
{
	if (lv_obj_has_state(obj, LV_STATE_DISABLED)) {
		return false;
	}

	for (; obj != NULL && obj != container; obj = lv_obj_get_parent(obj)) {
		if (lv_obj_is_hidden(obj)) {
			return false;
		}
	}

	return true;
}

lv_obj_t *reins_lvgl_next_in_tree(lv_obj_t *obj, const lv_obj_t *root)
{
	if (lv_obj_get_child_count(obj) > 0) {
		return lv_obj_get_child(obj, 0);
	}

	for (; obj != NULL && obj != root; obj = lv_obj_get_parent(obj)) {
		lv_obj_t *sibling = lv_obj_get_sibling(obj, 1);

		if (sibling != NULL) {
			return sibling;
		}
	}

	return NULL;
}

/* The usable widget before or after this one, NULL if there is no other one */
static lv_obj_t *find_neighbor(const struct reins_lvgl_window *window, const lv_obj_t *from,
			       bool forward)
{
	lv_obj_t *first = NULL;
	lv_obj_t *last = NULL;
	lv_obj_t *before = NULL;
	lv_obj_t *after = NULL;
	bool passed = false;

	for (lv_obj_t *obj = window->obj; obj != NULL;
	     obj = reins_lvgl_next_in_tree(obj, window->obj)) {
		if (obj == from) {
			passed = true;
			continue;
		}
		if (lv_obj_get_group(obj) != window->group || !is_usable(obj, window->obj)) {
			continue;
		}

		if (first == NULL) {
			first = obj;
		}
		if (!passed) {
			before = obj;
		} else if (after == NULL) {
			after = obj;
		}
		last = obj;
	}

	if (forward) {
		return after != NULL ? after : first;
	}

	return before != NULL ? before : last;
}

static void focus_neighbor(const struct reins_lvgl_window *window, bool forward)
{
	lv_obj_t *obj = find_neighbor(window, lv_group_get_focused(window->group), forward);

	if (obj != NULL) {
		lv_group_focus_obj(obj);
	}
}

static void show_focus(const struct reins_lvgl_window *window, lv_anim_enable_t anim)
{
	focus_visible = true;
	if (lv_group_get_focused(window->group) == NULL) {
		focus_neighbor(window, true);
	}
	update_focus(window->group);

	if (lv_group_get_focused(window->group) != NULL) {
		lv_obj_scroll_to_view_recursive(lv_group_get_focused(window->group), anim);
	}
}

/*
 * Directions
 */

/* One of the widgets contains the other one. */
static bool is_related(const lv_obj_t *a, const lv_obj_t *b)
{
	for (const lv_obj_t *obj = a; obj != NULL; obj = lv_obj_get_parent(obj)) {
		if (obj == b) {
			return true;
		}
	}
	for (const lv_obj_t *obj = b; obj != NULL; obj = lv_obj_get_parent(obj)) {
		if (obj == a) {
			return true;
		}
	}

	return false;
}

static bool is_covering(const lv_area_t *a, const lv_area_t *b)
{
	return a->x1 <= b->x2 && b->x1 <= a->x2 && a->y1 <= b->y2 && b->y1 <= a->y2;
}

/* The same as distance(), for widgets that cover each other: their centers decide. */
static int32_t center_distance(const lv_area_t *from, const lv_area_t *to, reins_action_t direction)
{
	/* Twice the distance, so that nothing gets lost when it is an odd number */
	int32_t x = (to->x1 + to->x2) - (from->x1 + from->x2);
	int32_t y = (to->y1 + to->y2) - (from->y1 + from->y2);
	int32_t gap;

	switch (direction) {
	case REINS_ACTION_UP:
		gap = -y;
		break;
	case REINS_ACTION_DOWN:
		gap = y;
		break;
	case REINS_ACTION_LEFT:
		gap = -x;
		break;
	default:
		gap = x;
		break;
	}

	return gap > 0 ? DIV_ROUND_UP(gap, 2) : -1;
}

/* How far a widget is away in one direction, or -1 if it is not on that side */
static int32_t distance(const lv_area_t *from, const lv_area_t *to, reins_action_t direction)
{
	int32_t gap;
	int32_t offset;

	switch (direction) {
	case REINS_ACTION_UP:
		gap = from->y1 - to->y2;
		break;
	case REINS_ACTION_DOWN:
		gap = to->y1 - from->y2;
		break;
	case REINS_ACTION_LEFT:
		gap = from->x1 - to->x2;
		break;
	default:
		gap = to->x1 - from->x2;
		break;
	}

	if (gap <= 0) {
		return -1;
	}

	/* Across the direction, 0 if the widgets are in the same row or column */
	if (direction == REINS_ACTION_UP || direction == REINS_ACTION_DOWN) {
		offset = MAX(to->x1 - from->x2, from->x1 - to->x2);
	} else {
		offset = MAX(to->y1 - from->y2, from->y1 - to->y2);
	}

	/* Prefer the same row or column to one that is closer, but diagonal. */
	return gap + 2 * MAX(offset, 0);
}

static lv_obj_t *find_nearest(const lv_group_t *group, lv_obj_t *root, const lv_obj_t *from,
			      reins_action_t direction)
{
	lv_obj_t *nearest = NULL;
	int32_t shortest = 0;
	lv_area_t from_area;

	lv_obj_get_coords(from, &from_area);

	for (lv_obj_t *obj = root; obj != NULL; obj = reins_lvgl_next_in_tree(obj, root)) {
		lv_area_t area;
		int32_t length;

		if (obj == from || lv_obj_get_group(obj) != group || !is_usable(obj, root)) {
			continue;
		}

		lv_obj_get_coords(obj, &area);
		if (is_covering(&from_area, &area) && !is_related(from, obj)) {
			/* On a small display, the user must still get to each of them. */
			length = center_distance(&from_area, &area, direction);
		} else {
			length = distance(&from_area, &area, direction);
		}
		if (length >= 0 && (nearest == NULL || length < shortest)) {
			nearest = obj;
			shortest = length;
		}
	}

	return nearest;
}

/* Show more of the page, or of the container that the widget is in. */
static bool scroll(lv_obj_t *from, const lv_obj_t *root, bool down)
{
	for (lv_obj_t *obj = from; obj != NULL; obj = lv_obj_get_parent(obj)) {
		int32_t rest = down ? lv_obj_get_scroll_bottom(obj) : lv_obj_get_scroll_top(obj);

		if (lv_obj_is_scrollable(obj) && rest > 0) {
			/* Leave some of the old content, so that the user finds the place. */
			int32_t height = lv_obj_get_content_height(obj) * 2 / 3;

			lv_obj_scroll_by_bounded(obj, 0, down ? -height : height, LV_ANIM_ON);
			return true;
		}
		if (obj == root) {
			break;
		}
	}

	return false;
}

/*
 * The innermost container comes first, then the one around it, up to the whole page.
 * So the focus does not leave widgets that belong together too early.
 */
static void move_focus(const struct reins_lvgl_window *window, reins_action_t direction)
{
	lv_obj_t *from = lv_group_get_focused(window->group);
	lv_obj_t *root = from;

	/* The page may have changed since it was drawn. */
	lv_obj_update_layout(window->obj);

	while (root != NULL && root != window->obj) {
		lv_obj_t *to;

		root = lv_obj_get_parent(root);
		to = root != NULL ? find_nearest(window->group, root, from, direction) : NULL;
		if (to != NULL) {
			/* LVGL scrolls to it. */
			lv_group_focus_obj(to);
			return;
		}
	}

	/* There is nothing on this side, but maybe text that is not visible yet. */
	if (direction == REINS_ACTION_UP || direction == REINS_ACTION_DOWN) {
		bool down = direction == REINS_ACTION_DOWN;

		bool moved = scroll(from != NULL ? from : window->obj, window->obj, down);

#ifdef CONFIG_REINS_DIALOG
		/* The buttons of a dialog are not in the part that scrolls. */
		if (!moved && window->text != NULL) {
			(void)scroll(window->text, window->obj, down);
		}
#else
		ARG_UNUSED(moved);
#endif
	}
}

/*
 * Actions
 */

/* The element that the user edits comes before the page. */
static bool edit(lv_group_t *group, reins_action_t action)
{
	lv_obj_t *obj = lv_group_get_focused(group);

	if (!lv_group_get_editing(group)) {
		return false;
	}
	if (obj == NULL || !lv_obj_is_editable(obj)) {
		/* The page has deleted the element in the meantime. */
		lv_group_set_editing(group, false);
		return false;
	}

	switch (action) {
	case REINS_ACTION_PREVIOUS:
		step(-1);
		return true;
	case REINS_ACTION_NEXT:
		step(1);
		return true;
	case REINS_ACTION_UP:
		(void)lv_group_send_data(group, LV_KEY_UP);
		return true;
	case REINS_ACTION_DOWN:
		(void)lv_group_send_data(group, LV_KEY_DOWN);
		return true;
	case REINS_ACTION_LEFT:
		(void)lv_group_send_data(group, LV_KEY_LEFT);
		return true;
	case REINS_ACTION_RIGHT:
		(void)lv_group_send_data(group, LV_KEY_RIGHT);
		return true;
	case REINS_ACTION_SELECT:
		press();
		return true;
	case REINS_ACTION_BACK:
		/* A list that is open closes with this key. */
		(void)lv_group_send_data(group, LV_KEY_ESC);
		lv_group_set_editing(group, false);
		return true;
	default:
		return false;
	}
}

void reins_lvgl_focus_action(reins_action_t action)
{
	struct reins_lvgl_window *window = active();

	if (window == NULL || edit(window->group, action) || reins_backend_action(action)) {
		return;
	}
	/* The page or the core may have changed what is visible. */
	window = active();

	/* The rest is only for select and for movement. */
	if (!IN_RANGE(action, REINS_ACTION_PREVIOUS, REINS_ACTION_SELECT) &&
	    !IN_RANGE(action, REINS_ACTION_UP, REINS_ACTION_RIGHT)) {
		return;
	}

	/* Do not use an element that the user cannot recognize. */
	if (!focus_visible) {
		show_focus(window, LV_ANIM_ON);
		if (lv_group_get_focused(window->group) != NULL) {
			return;
		}
	}

	switch (action) {
	case REINS_ACTION_PREVIOUS:
		focus_neighbor(window, false);
		break;
	case REINS_ACTION_NEXT:
		focus_neighbor(window, true);
		break;
	case REINS_ACTION_SELECT:
		press();
		break;
	default:
		move_focus(window, action);
		break;
	}
}

/*
 * Pages
 */

int reins_lvgl_focus_init(lv_display_t *display)
{
	lv_indev_t *indev = NULL;

	/* Without a touch panel, the focus is visible from the start. */
	focus_visible = true;
	while ((indev = lv_indev_get_next(indev)) != NULL) {
		if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER) {
			lv_indev_add_event_cb(indev, touched, LV_EVENT_PRESSED, NULL);
			focus_visible = false;
		}
	}

	editor = lv_indev_create();
	if (editor == NULL) {
		return -ENOMEM;
	}
	lv_indev_set_type(editor, LV_INDEV_TYPE_ENCODER);
	lv_indev_set_read_cb(editor, read_editor);
	lv_indev_set_display(editor, display);
	/* LVGL only reads it when there is an action. */
	lv_indev_set_mode(editor, LV_INDEV_MODE_EVENT);
#ifdef CONFIG_REINS_LVGL_TEXT_ROLL
	lv_display_add_event_cb(display, update_roll, LV_EVENT_REFR_START, NULL);
#endif

	return 0;
}

int reins_lvgl_focus_create(struct reins_lvgl_window *window)
{
	window->group = lv_group_create();
	if (window->group == NULL) {
		return -ENOMEM;
	}

	lv_group_set_focus_cb(window->group, update_focus);
	/* The page is about to create its widgets. */
	lv_group_set_default(window->group);

	return 0;
}

void reins_lvgl_focus_show(struct reins_lvgl_window *window)
{
	lv_obj_t *obj = lv_group_get_focused(window->group);

	current = window;
	lv_group_set_default(window->group);
	if (dialog != NULL && window != dialog) {
		/* The dialog keeps the actions, for example during a page change. */
		return;
	}
	lv_indev_set_group(editor, window->group);

	if (focus_visible) {
		show_focus(window, LV_ANIM_OFF);
		return;
	}

	/*
	 * LVGL gives the focus to the first element at once, and scrolls to it.
	 * With touch, the page has to start at the top.
	 */
	while (obj != NULL) {
		lv_obj_stop_scroll_anim(obj);
		obj = lv_obj_get_parent(obj);
	}
}

#ifdef CONFIG_REINS_DIALOG
void reins_lvgl_focus_dialog_show(struct reins_lvgl_window *window, uint16_t position)
{
	if (current != NULL) {
		reins_lvgl_focus_hide(current);
	}
	dialog = window;
	lv_indev_set_group(editor, window->group);
	if (position > 0) {
		reins_lvgl_focus_set(window, position);
	} else if (window->text != NULL) {
		/* A new dialog starts at the top. LVGL may have scrolled to the first answer. */
		lv_obj_stop_scroll_anim(window->text);
		lv_obj_scroll_to_y(window->text, 0, LV_ANIM_OFF);
	}
	if (focus_visible) {
		show_focus(window, LV_ANIM_OFF);
	}
#ifdef CONFIG_REINS_LVGL_TEXT_ROLL
	dialog_new = true;
	reins_lvgl_focus_roll(false);
#endif
}

void reins_lvgl_focus_dialog_hide(void)
{
	dialog = NULL;
	if (current != NULL) {
		reins_lvgl_focus_show(current);
		reins_lvgl_focus_roll(false);
	}
}
#endif /* CONFIG_REINS_DIALOG */

void reins_lvgl_focus_hide(struct reins_lvgl_window *window)
{
	lv_obj_t *obj = lv_group_get_focused(window->group);

	if (obj != NULL) {
		lv_obj_remove_state(obj, LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY | LV_STATE_EDITED);
	}
}

void reins_lvgl_focus_delete(struct reins_lvgl_window *window)
{
	lv_group_delete(window->group);
	window->group = NULL;
	if (current == window) {
		current = NULL;
	}
	/* If the page did not open, the old one is still visible. */
	lv_group_set_default(current != NULL ? current->group : NULL);
}

uint16_t reins_lvgl_focus_get(const struct reins_lvgl_window *window)
{
	const lv_obj_t *focused = lv_group_get_focused(window->group);
	uint16_t position = 0;

	if (focused == NULL) {
		return 0;
	}

	for (lv_obj_t *obj = window->obj; obj != NULL;
	     obj = reins_lvgl_next_in_tree(obj, window->obj)) {
		if (obj == focused) {
			return position;
		}
		if (lv_obj_get_group(obj) == window->group) {
			position++;
		}
	}

	return 0;
}

void reins_lvgl_focus_set(struct reins_lvgl_window *window, uint16_t position)
{
	lv_obj_t *found = NULL;

	for (lv_obj_t *obj = window->obj; obj != NULL;
	     obj = reins_lvgl_next_in_tree(obj, window->obj)) {
		if (lv_obj_get_group(obj) != window->group) {
			continue;
		}
		found = obj;
		if (position == 0) {
			break;
		}
		position--;
	}

	if (found == NULL || !is_usable(found, window->obj)) {
		/* It cannot be used any more, so leave the focus at the start. */
		return;
	}

	lv_group_focus_obj(found);
	lv_obj_scroll_to_view_recursive(found, LV_ANIM_OFF);
}
