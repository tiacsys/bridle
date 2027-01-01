/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Apps of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_APP_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_APP_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/iterable_sections.h>

#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Declaring and listing apps
 * @defgroup reins_app Apps
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @brief State type of an app or a page that has no state */
struct reins_no_state {};

/** @brief An app. Define it with REINS_APP_DEFINE(). */
struct reins_app {
	/** Name, the first part of a page name such as `bake/main` */
	const char *name;
	/** Title that the user sees */
	const struct reins_text *title;
	/** Name of the page that opens when only the app is named */
	const char *default_page;
	/** App state in static RAM, shared by all pages of the app */
	void *state;
	/** Position in lists, lower numbers come first */
	uint16_t order;
	/** Do not show the app in the launcher */
	bool hidden;
};

/**
 * @brief Define an app
 *
 * The app state is zeroed at boot and survives page changes. Reins never
 * resets it. Only access it on the UI thread.
 *
 * The name is a global symbol, so two apps with the same name do not link.
 *
 * @param _name         Name, a C identifier without quotes
 * @param _title        Pointer to the title, see REINS_TEXT_DEFINE()
 * @param _default_page Name of the default page, as a string
 * @param _state_type   Type of the app state, or `struct reins_no_state`
 * @param ...           Optional members, such as `.order = CONFIG_BAKE_ORDER`
 */
#define REINS_APP_DEFINE(_name, _title, _default_page, _state_type, ...)                           \
	static _state_type _reins_app_state_##_name;                                               \
	extern const Z_DECL_ALIGN(struct reins_app) _reins_app_##_name;                            \
	const STRUCT_SECTION_ITERABLE(reins_app,                                                   \
				      _reins_app_##_name) = {.name = #_name,                       \
							     .title = _title,                      \
							     .default_page = _default_page,        \
							     .state = &_reins_app_state_##_name,   \
							     __VA_ARGS__}

/**
 * @brief Get the next app, sorted by order and then by name
 *
 * Hidden apps are included.
 *
 * @param prev Previous app, or NULL to get the first one
 *
 * @return The next app, or NULL after the last one
 */
const struct reins_app *reins_app_next(const struct reins_app *prev);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_APP_H_ */
