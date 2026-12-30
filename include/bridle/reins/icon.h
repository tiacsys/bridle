/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Icons of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_ICON_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_ICON_H_

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Pictures that the build makes from SVG files
 * @defgroup reins_icon Icons
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @brief Size of an icon */
enum reins_icon_size {
	/** For a row or a button, @kconfig{CONFIG_REINS_ICON_SMALL} pixels wide and high */
	REINS_ICON_SMALL,
	/** For a tile or a dialog, @kconfig{CONFIG_REINS_ICON_LARGE} pixels wide and high */
	REINS_ICON_LARGE,
};

/**
 * @brief An icon
 *
 * Name it in `CMakeLists.txt` with `reins_icons()`, and include `reins_icons.h`. The build then
 * makes a constant with this type, `symbol_<name>` or `icon_<name>`.
 */
struct reins_icon {
	/** Small picture in the format of the backend, or NULL if the build has not made it */
	const void *small;
	/** Large picture, or NULL */
	const void *large;
	/** It has no colors of its own, and gets the one of the text next to it. */
	bool symbol;
};

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_ICON_H_ */
