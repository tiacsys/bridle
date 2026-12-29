/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The code of the tutorial "Your first app", see the documentation of Reins. */

#include <errno.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

REINS_TEXT_DEFINE(bake_title, "Bake");

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *label = lv_label_create(reins_lvgl_container(ctx));

	if (label == NULL) {
		return -ENOMEM;
	}

	lv_label_set_text(label, reins_text(&bake_title));
	lv_obj_center(label);

	return 0;
}

REINS_APP_DEFINE(bake, &bake_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(bake, main, &bake_title, struct reins_no_state, .open = main_open);
