/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Finds texts that the user cannot read completely, for the shell command "reins fit".
 *
 * It compares the size of each text with the space that the label and the widgets around it leave,
 * and looks for widgets that LVGL draws over it. A text that the user can scroll into view is
 * fine. While a dialog is visible, only the dialog counts, because it covers the page on purpose.
 */

#include <lvgl.h>
#include <lvgl_private.h>

#include <bridle/reins/backend.h>

#include "reins_lvgl_internal.h"

/* The value of lv_label_t::dot_begin without dots, which LVGL only has in its C file */
#define NO_DOTS UINT32_MAX

/* Lines have some empty space around their letters, so this many pixels hide nothing. */
#define LINE_SPACE 1

static bool is_label(const lv_obj_t *obj)
{
	return lv_obj_check_type(obj, &lv_label_class);
}

static bool is_shown(const lv_obj_t *obj)
{
	if (lv_obj_get_style_opa_recursive(obj, LV_PART_MAIN) <= LV_OPA_MIN) {
		return false;
	}
	while (obj != NULL && !lv_obj_is_hidden(obj)) {
		obj = lv_obj_get_parent(obj);
	}

	return obj == NULL;
}

/* A text that moves by itself shows all of its parts after some time. */
static bool rolls(const lv_obj_t *label)
{
	lv_label_long_mode_t mode = lv_label_get_long_mode(label);

	/* Reins gives a text its dots back while another element has the focus. */
	return mode == LV_LABEL_LONG_MODE_SCROLL || mode == LV_LABEL_LONG_MODE_SCROLL_CIRCULAR ||
	       reins_lvgl_can_roll(label);
}

static bool has_dots(const lv_obj_t *label)
{
	return lv_label_get_long_mode(label) == LV_LABEL_LONG_MODE_DOTS &&
	       ((const lv_label_t *)label)->dot_begin != NO_DOTS;
}

/*
 * Get the area of the text, which is smaller than the label if there is space around it, and
 * larger if the text does not fit into the label.
 */
static lv_area_t text_area(const lv_obj_t *label)
{
	lv_point_t size = ((const lv_label_t *)label)->text_size;
	lv_text_align_t align =
		lv_obj_calculate_style_text_align(label, LV_PART_MAIN, lv_label_get_text(label));
	lv_area_t area;
	int32_t space;

	lv_obj_get_content_coords(label, &area);
	if (reins_lvgl_can_roll(label)) {
		/* The size is that of all lines, but the text rolls as one line. */
		size.x = LV_MIN(size.x, lv_area_get_width(&area));
		size.y = LV_MIN(size.y, lv_font_get_line_height(
						lv_obj_get_style_text_font(label, LV_PART_MAIN)));
	} else if (rolls(label) || has_dots(label)) {
		/* LVGL makes these fit. It never adds dots to a text of up to three characters. */
		size.x = LV_MIN(size.x, lv_area_get_width(&area));
		size.y = LV_MIN(size.y, lv_area_get_height(&area));
	}

	space = lv_area_get_width(&area) - size.x;
	if (align == LV_TEXT_ALIGN_CENTER) {
		area.x1 += space / 2;
	} else if (align == LV_TEXT_ALIGN_RIGHT) {
		area.x1 += space;
	}
	area.x2 = area.x1 + size.x - 1;
	area.y2 = area.y1 + size.y - 1;

	return area;
}

static bool fits_x(const lv_area_t *area, const lv_area_t *space)
{
	return area->x1 >= space->x1 && area->x2 <= space->x2;
}

static bool fits_y(const lv_area_t *area, const lv_area_t *space)
{
	return area->y1 >= space->y1 - LINE_SPACE && area->y2 <= space->y2 + LINE_SPACE;
}

static bool is_inside(const lv_area_t *area, const lv_area_t *space)
{
	return fits_x(area, space) && fits_y(area, space);
}

/*
 * By default, LVGL lets the user scroll in every direction. Nobody expects a list to scroll to the
 * side, so this only counts if it is the only direction, or if the widget snaps from page to page.
 * A text area with one line follows its cursor.
 */
static bool scrolls_sideways(const lv_obj_t *obj)
{
#if LV_USE_TEXTAREA
	if (lv_obj_has_class(obj, &lv_textarea_class)) {
		return true;
	}
#endif

	return (lv_obj_get_scroll_dir(obj) & LV_DIR_VER) == 0 ||
	       lv_obj_get_scroll_snap_x(obj) != LV_SCROLL_SNAP_NONE;
}

/* Can the user scroll the parent until it shows this area of its child? */
static bool can_scroll_to(const lv_obj_t *parent, const lv_obj_t *child, const lv_area_t *area)
{
	lv_dir_t dir = lv_obj_get_scroll_dir(parent);
	const lv_area_t *space = &parent->coords;

	if (!lv_obj_is_scrollable(parent) || lv_obj_is_floating(child)) {
		return false;
	}

	if (!fits_x(area, space) &&
	    (!scrolls_sideways(parent) ||
	     (area->x1 < space->x1 && ((dir & LV_DIR_LEFT) == 0 ||
				       space->x1 - area->x1 > lv_obj_get_scroll_left(parent))) ||
	     (area->x2 > space->x2 && ((dir & LV_DIR_RIGHT) == 0 ||
				       area->x2 - space->x2 > lv_obj_get_scroll_right(parent))))) {
		return false;
	}

	return fits_y(area, space) ||
	       ((area->y1 >= space->y1 ||
		 ((dir & LV_DIR_TOP) != 0 &&
		  space->y1 - area->y1 <= lv_obj_get_scroll_top(parent))) &&
		(area->y2 <= space->y2 ||
		 ((dir & LV_DIR_BOTTOM) != 0 &&
		  area->y2 - space->y2 <= lv_obj_get_scroll_bottom(parent))));
}

/*
 * Does the label or a widget around it cut off a part of the text? If not, "area" becomes the part
 * that is visible now. It is empty if the user has to scroll first.
 */
static bool is_cut(const lv_obj_t *label, lv_area_t *area)
{
	const lv_obj_t *child = label;
	lv_area_t content;

	lv_obj_get_content_coords(label, &content);
	if (!is_inside(area, &content)) {
		return true;
	}

	for (const lv_obj_t *obj = lv_obj_get_parent(label); obj != NULL;
	     obj = lv_obj_get_parent(obj)) {
		if (!lv_obj_is_overflow_visible(obj) && !is_inside(area, &obj->coords)) {
			if (!can_scroll_to(obj, child, area)) {
				return true;
			}
			if (!lv_area_intersect(area, area, &obj->coords)) {
				lv_area_set(area, 0, 0, -1, -1);
				return false;
			}
		}
		child = obj;
	}

	return false;
}

/* How much the area of the widget hides what is below it */
static lv_opa_t opa_of(const lv_obj_t *obj)
{
	lv_opa_t opa = lv_obj_get_style_opa_recursive(obj, LV_PART_MAIN);

#if LV_USE_IMAGE
	if (lv_obj_has_class(obj, &lv_image_class)) {
		return opa;
	}
#endif

	return LV_OPA_MIX2(opa, lv_obj_get_style_bg_opa(obj, LV_PART_MAIN));
}

/* Does this widget paint over its area? Then "area" becomes the part that is visible. */
static bool paints(const lv_obj_t *obj, lv_area_t *area)
{
	if (!is_shown(obj)) {
		return false;
	}

	if (is_label(obj) && lv_label_get_text(obj)[0] != '\0') {
		*area = text_area(obj);
		if (!lv_area_intersect(area, area, &obj->coords)) {
			return false;
		}
	} else if (opa_of(obj) >= LV_OPA_50) {
		*area = obj->coords;
	} else {
		return false;
	}

	/* This also cuts the area to what the widgets around it show. */
	return lv_obj_area_is_visible(obj, area);
}

static bool overlaps(const lv_obj_t *obj, const lv_area_t *text)
{
	lv_area_t area;

	return paints(obj, &area) && lv_area_intersect(&area, &area, text) &&
	       lv_area_get_width(&area) > LINE_SPACE && lv_area_get_height(&area) > LINE_SPACE;
}

/* LVGL draws a parent before its children, and the children in their order. */
static bool is_covered(lv_obj_t *label, const lv_obj_t *root, const lv_area_t *text)
{
	lv_display_t *display = lv_obj_get_display(label);
	lv_obj_t *const layers[] = {
		lv_display_get_layer_top(display),
		lv_display_get_layer_sys(display),
	};

	for (lv_obj_t *obj = reins_lvgl_next_in_tree(label, root); obj != NULL;
	     obj = reins_lvgl_next_in_tree(obj, root)) {
		if (overlaps(obj, text)) {
			return true;
		}
	}
	if (root == reins_lvgl_dialog_obj()) {
		/* It is on such a layer itself. */
		return false;
	}
	for (size_t i = 0; i < ARRAY_SIZE(layers); i++) {
		for (lv_obj_t *obj = layers[i]; obj != NULL;
		     obj = reins_lvgl_next_in_tree(obj, layers[i])) {
			if (overlaps(obj, text)) {
				return true;
			}
		}
	}

	return false;
}

/* The id of the label, or of the widget that it belongs to */
static const char *find_id(const lv_obj_t *label)
{
#ifdef CONFIG_REINS_ELEMENT_IDS
	for (const lv_obj_t *obj = label; obj != NULL; obj = lv_obj_get_parent(obj)) {
		if (lv_obj_get_name(obj) != NULL) {
			return lv_obj_get_name(obj);
		}
	}
#endif

	return NULL;
}

static bool find_problem(lv_obj_t *label, const lv_obj_t *root, enum reins_fit_problem *problem)
{
	lv_area_t area = text_area(label);

	if ((has_dots(label) && !rolls(label)) || reins_lvgl_status_bar_has_shortened(label)) {
		*problem = REINS_FIT_SHORTENED;
		return true;
	}
	if (is_cut(label, &area)) {
		*problem = REINS_FIT_CUT;
		return true;
	}
	if (is_covered(label, root, &area)) {
		*problem = REINS_FIT_COVERED;
		return true;
	}

	return false;
}

void reins_lvgl_check_fit(reins_fit_cb_t callback, void *user_data)
{
	lv_obj_t *root = reins_lvgl_dialog_obj();

	if (root == NULL) {
		root = lv_display_get_screen_active(lv_display_get_default());
	}

	for (lv_obj_t *obj = root; obj != NULL; obj = reins_lvgl_next_in_tree(obj, root)) {
		struct reins_fit_finding finding;

		if (is_label(obj) && lv_label_get_text(obj)[0] != '\0' && is_shown(obj) &&
		    find_problem(obj, root, &finding.problem)) {
			finding.id = find_id(obj);
			finding.text = lv_label_get_text(obj);
			callback(&finding, user_data);
		}
	}
}
