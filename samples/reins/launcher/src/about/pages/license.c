/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The license page has nothing but content. */

#include <errno.h>

#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "about/about_app.h"

REINS_TEXT_DEFINE(about_license_text, "The code of this sample is available under the "
				      "Apache License, Version 2.0.");

static int license_open(struct reins_page_context *ctx)
{
	lv_obj_t *content = reins_layout_plain(ctx);
	lv_obj_t *text;

	if (content == NULL) {
		return -ENOMEM;
	}

	text = about_add_text(content, "license");
	if (text == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text(text, reins_text(&about_license_text));

	return 0;
}

REINS_PAGE_DEFINE(about, license, &about_license, struct reins_no_state, .open = license_open);
