/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * An app that only shows texts. Its main page has a button below the content, and the
 * second page has nothing but content.
 */

#include <errno.h>

#include <zephyr/sys/util.h>
#include <zephyr/version.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

REINS_TEXT_DEFINE(about_title, "About");
REINS_TEXT_DEFINE(about_license, "License");
REINS_TEXT_DEFINE(about_license_text, "The code of this sample is available under the "
				      "Apache License, Version 2.0.");

/* A text that uses the whole width, with as many lines as it needs. */
static lv_obj_t *add_text(lv_obj_t *parent, const char *id)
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

static void open_license(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_open("about/license", NULL, 0);
}

static int main_open(struct reins_page_context *ctx)
{
	const struct buckle_button button = {
		.id = "open-license",
		.title = reins_text(&about_license),
		.clicked = open_license,
	};
	lv_obj_t *content = reins_layout_content(ctx, &button, 1);
	lv_obj_t *device;

	if (content == NULL) {
		return -ENOMEM;
	}

	device = add_text(content, "device");
	if (device == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text_fmt(device, "%s\nZephyr %s", CONFIG_BOARD, KERNEL_VERSION_STRING);

	return 0;
}

static int license_open(struct reins_page_context *ctx)
{
	lv_obj_t *content = reins_layout_plain(ctx);
	lv_obj_t *text;

	if (content == NULL) {
		return -ENOMEM;
	}

	text = add_text(content, "license");
	if (text == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text(text, reins_text(&about_license_text));

	return 0;
}

REINS_APP_DEFINE(about, &about_title, "main", struct reins_no_state, .order = CONFIG_ABOUT_ORDER,
		 .hidden = IS_ENABLED(CONFIG_ABOUT_HIDDEN));

REINS_PAGE_DEFINE(about, main, &about_title, struct reins_no_state, .open = main_open);
REINS_PAGE_DEFINE(about, license, &about_license, struct reins_no_state, .open = license_open);
