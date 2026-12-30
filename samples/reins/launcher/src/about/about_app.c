/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* An app that only shows texts, so it has no state. */

#include <zephyr/sys/util.h>

#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "about_app.h"

REINS_TEXT_DEFINE(about_title, "About");
REINS_TEXT_DEFINE(about_license, "License");

lv_obj_t *about_add_text(lv_obj_t *parent, const char *id)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		reins_lvgl_set_id(label, id);
		lv_obj_set_width(label, LV_PCT(90));
		lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
		lv_obj_center(label);
	}

	return label;
}

REINS_APP_DEFINE(about, &about_title, "main", struct reins_no_state, .order = CONFIG_ABOUT_ORDER,
		 .hidden = IS_ENABLED(CONFIG_ABOUT_HIDDEN), .icon = &icon_question_circle);
