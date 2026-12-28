/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The launcher shows all apps. It is an ordinary app, so a product can leave it out or
 * bring its own.
 */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

LOG_MODULE_REGISTER(reins_app_launcher, CONFIG_REINS_APP_LAUNCHER_LOG_LEVEL);

REINS_TEXT_DEFINE(launcher_title, "Apps", "title of the list of all apps");

static int launcher_open(struct reins_page_context *ctx)
{
	lv_obj_t *list = reins_layout_list(ctx);
	int count = 0;

	if (list == NULL) {
		return -ENOMEM;
	}

	for (const struct reins_app *app = reins_app_next(NULL); app != NULL;
	     app = reins_app_next(app)) {
		const struct buckle_row row = {
			.id = app->name,
			.title = reins_text(app->title),
			/* The name of an app alone means its default page. */
			.page = app->name,
		};

		if (app->hidden || app == ctx->page->app) {
			continue;
		}
		if (buckle_list_add(list, &row) == NULL) {
			return -ENOMEM;
		}
		count++;
	}

	if (count == 0) {
		LOG_WRN("There is no app to show");
	}

	return 0;
}

REINS_APP_DEFINE(launcher, &launcher_title, "main", struct reins_no_state,
		 .order = CONFIG_REINS_APP_LAUNCHER_ORDER,
		 .hidden = IS_ENABLED(CONFIG_REINS_APP_LAUNCHER_HIDDEN));

REINS_PAGE_DEFINE(launcher, main, &launcher_title, struct reins_no_state, .open = launcher_open);
