/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Layouts for pages, built from the components of Buckles. All of them have the same
 * structure: the main part takes the space that the bar at the bottom leaves.
 */

#include <stdbool.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/button_bar.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/navigation.h>

#include "buckles/buckles_internal.h"
#include "reins_internal.h"

/* The same as a key for back, so the page can intercept it, too. */
static void back_clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_core_trigger(REINS_ACTION_BACK);
}

/* Complete a page whose main part exists. If this fails, it deletes the main part. */
static lv_obj_t *finish(const struct reins_page_context *ctx, lv_obj_t *main_part,
			const struct buckle_button *buttons, size_t count)
{
	const struct buckle_button_bar bar = {
		.buttons = buttons,
		.count = count,
		.back = reins_needs_back_button(ctx) ? back_clicked : NULL,
	};

	if (main_part == NULL) {
		return NULL;
	}

	if ((bar.count > 0 || bar.back != NULL) &&
	    buckle_button_bar_create(reins_lvgl_container(ctx), &bar) == NULL) {
		lv_obj_delete(main_part);
		return NULL;
	}

	lv_obj_set_width(main_part, LV_PCT(100));
	lv_obj_set_flex_grow(main_part, 1);
	lv_obj_set_flex_flow(reins_lvgl_container(ctx), LV_FLEX_FLOW_COLUMN);

	return main_part;
}

lv_obj_t *reins_layout_list(const struct reins_page_context *ctx)
{
	return finish(ctx, buckle_list_create(reins_lvgl_container(ctx), NULL), NULL, 0);
}

lv_obj_t *reins_layout_content(const struct reins_page_context *ctx,
			       const struct buckle_button *buttons, size_t count)
{
	lv_obj_t *content = buckles_container(reins_lvgl_container(ctx), NULL);

	if (content != NULL) {
		lv_obj_set_style_pad_all(content, reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL), 0);
	}

	return finish(ctx, content, buttons, count);
}

lv_obj_t *reins_layout_plain(const struct reins_page_context *ctx)
{
	return finish(ctx, buckles_container(reins_lvgl_container(ctx), NULL), NULL, 0);
}
