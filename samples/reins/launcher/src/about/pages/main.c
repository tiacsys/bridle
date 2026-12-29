/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The main page has a button below its content. */

#include <errno.h>

#include <zephyr/sys/util.h>
#include <zephyr/version.h>

#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "about/about_app.h"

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

	device = about_add_text(content, "device");
	if (device == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text_fmt(device, "%s\nZephyr %s", CONFIG_BOARD, KERNEL_VERSION_STRING);

	return 0;
}

REINS_PAGE_DEFINE(about, main, &about_title, struct reins_no_state, .open = main_open);
