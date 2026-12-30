/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The page as a list: one row for each app, with a small icon and the title next to it */

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "launcher.h"

/* Does any app have an icon? If not, the list looks better without a column for icons. */
static bool has_icons(void)
{
	for (const struct reins_app *app = launcher_next(NULL); app != NULL;
	     app = launcher_next(app)) {
		if (app->icon != NULL && reins_lvgl_icon(app->icon, REINS_ICON_SMALL) != NULL) {
			return true;
		}
	}

	return false;
}

static int launcher_open(struct reins_page_context *ctx)
{
	const struct reins_icon *other = has_icons() ? &icon_apps : NULL;
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	for (const struct reins_app *app = launcher_next(NULL); app != NULL;
	     app = launcher_next(app)) {
		const struct buckle_row row = {
			.id = app->name,
			.title_id = app->title,
			.icon_id = app->icon != NULL ? app->icon : other,
			/* The name of an app alone means its default page. */
			.page = app->name,
		};

		if (buckle_list_add(list, &row) == NULL) {
			return -ENOMEM;
		}
	}

	return 0;
}

REINS_PAGE_DEFINE(launcher, main, &launcher_title, struct reins_no_state, .open = launcher_open);
