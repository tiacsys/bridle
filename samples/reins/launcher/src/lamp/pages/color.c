/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The color page is a list, and the user selects one of its rows. */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "lamp/lamp_app.h"

REINS_TEXT_DEFINE(lamp_current, "Current", "marks the color that the lamp has now");

static void select_color(lv_event_t *event)
{
	/* The rows have the same order as the colors. */
	lamp_set_color(lv_event_get_user_data(event),
		       lv_obj_get_index(lv_event_get_target_obj(event)));
	reins_back();
}

static int color_open(struct reins_page_context *ctx)
{
	struct lamp *lamp = REINS_APP_STATE(lamp, ctx);
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	ARRAY_FOR_EACH_PTR(lamp_colors, color) {
		bool current = color == &lamp_colors[lamp->color];
		const struct buckle_row row = {
			.id = color->id,
			.title = reins_text(color->name),
			.value = current ? reins_text(&lamp_current) : NULL,
			.clicked = select_color,
			.user_data = lamp,
		};

		if (buckle_list_add(list, &row) == NULL) {
			return -ENOMEM;
		}
	}

	return 0;
}

REINS_PAGE_DEFINE(lamp, color, &lamp_color, struct reins_no_state, .open = color_open);
