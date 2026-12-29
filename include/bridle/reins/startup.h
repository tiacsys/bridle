/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Startup handlers of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_STARTUP_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_STARTUP_H_

#include <zephyr/sys/iterable_sections.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Code of a product that runs before the home page opens
 * @defgroup reins_startup Startup
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @brief A startup handler. Define it with REINS_STARTUP_DEFINE(). */
struct reins_startup {
	/** Name for the log */
	const char *name;
	/** Function to call */
	int (*handler)(void);
};

/**
 * @brief Define a startup handler
 *
 * It runs once on the UI thread, after the check of the configuration and
 * before the home page opens. It does not run if the configuration has an
 * error. If it calls reins_open(), that page opens on top of the home page, for
 * example to set up the device for the first time.
 *
 * Reins does not lock the toolkit meanwhile. If a handler uses LVGL, it has to call
 * lvgl_lock() itself.
 *
 * If it returns an error, Reins logs it and continues. The order of several
 * handlers is not defined.
 *
 * @param _name    Name, a C identifier without quotes
 * @param _handler Function without parameters that returns 0 or a negative
 *                 error code
 */
#define REINS_STARTUP_DEFINE(_name, _handler)                                                      \
	extern const Z_DECL_ALIGN(struct reins_startup) _reins_startup_##_name;                    \
	const STRUCT_SECTION_ITERABLE(reins_startup, _reins_startup_##_name) = {                   \
		.name = #_name,                                                                    \
		.handler = _handler,                                                               \
	}

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_STARTUP_H_ */
