/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The launcher shows all apps. It is an ordinary app, so a product can leave it out or
 * bring its own. Its page has several versions, see CONFIG_REINS_APP_LAUNCHER_PAGE_MAIN_LIST.
 */

#include <stddef.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/reins.h>

#include "launcher.h"

LOG_MODULE_REGISTER(reins_app_launcher, CONFIG_REINS_APP_LAUNCHER_LOG_LEVEL);

REINS_TEXT_DEFINE(launcher_title, "Apps", "title of the list of all apps");

REINS_APP_DEFINE(launcher, &launcher_title, "main", struct reins_no_state,
		 .order = CONFIG_REINS_APP_LAUNCHER_ORDER,
		 .hidden = IS_ENABLED(CONFIG_REINS_APP_LAUNCHER_HIDDEN));

const struct reins_app *launcher_next(const struct reins_app *prev)
{
	const struct reins_app *app = reins_app_next(prev);

	while (app != NULL && (app->hidden || app == &_reins_app_launcher)) {
		app = reins_app_next(app);
	}
	if (app == NULL && prev == NULL) {
		LOG_WRN("There is no app to show");
	}

	return app;
}
