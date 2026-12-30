/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Icons that the build has made from SVG files.
 *
 * A symbol is only a shape. LVGL draws it in one color, but it does not take that color from the
 * text next to it. So Reins sets the color each time that LVGL draws the symbol. Then it is right
 * in all states of a row or a button, and nobody has to tell the symbol when the state changes.
 */

#include <stddef.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/icon.h>

static void color_symbol(lv_event_t *event)
{
	lv_draw_task_t *task = lv_event_get_draw_task(event);
	lv_draw_image_dsc_t *image = lv_draw_task_get_image_dsc(task);

	if (image != NULL) {
		lv_obj_t *obj = lv_event_get_target_obj(event);
		/* A theme can change all colors of a widget that is pressed or disabled. */
		lv_color32_t recolor = lv_obj_get_style_recolor_recursive(obj, LV_PART_MAIN);

		image->recolor =
			lv_color_mix(lv_color_make(recolor.red, recolor.green, recolor.blue),
				     lv_obj_get_style_text_color(obj, LV_PART_MAIN), recolor.alpha);
	}
}

const void *reins_lvgl_icon(const struct reins_icon *icon, enum reins_icon_size size)
{
	const void *wanted = size == REINS_ICON_LARGE ? icon->large : icon->small;
	const void *other = size == REINS_ICON_LARGE ? icon->small : icon->large;

	return wanted != NULL ? wanted : other;
}

void reins_lvgl_set_icon(lv_obj_t *image, const struct reins_icon *icon, enum reins_icon_size size)
{
	lv_obj_remove_event_cb(image, color_symbol);
	lv_obj_set_send_draw_task_events(image, icon->symbol);
	if (icon->symbol) {
		lv_obj_add_event_cb(image, color_symbol, LV_EVENT_DRAW_TASK_ADDED, NULL);
	}
	if (reins_lvgl_icon(icon, size) != NULL) {
		lv_image_set_src(image, reins_lvgl_icon(icon, size));
	}
}
