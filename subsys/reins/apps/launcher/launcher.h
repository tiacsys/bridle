/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* What the versions of the launcher page share */

#ifndef BRIDLE_SUBSYS_REINS_APPS_LAUNCHER_LAUNCHER_H_
#define BRIDLE_SUBSYS_REINS_APPS_LAUNCHER_LAUNCHER_H_

#include <bridle/reins/reins.h>

REINS_APP_DECLARE(launcher, struct reins_no_state);
REINS_TEXT_DECLARE(launcher_title);

/**
 * @brief Get the next app that the user can open from the launcher
 *
 * @param prev Previous app, or NULL to get the first one
 *
 * @return The next app, or NULL after the last one
 */
const struct reins_app *launcher_next(const struct reins_app *prev);

#endif /* BRIDLE_SUBSYS_REINS_APPS_LAUNCHER_LAUNCHER_H_ */
