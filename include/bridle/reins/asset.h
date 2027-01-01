/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Large pictures of pages.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_ASSET_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_ASSET_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Large pictures that belong to a page
 * @defgroup reins_asset Assets
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/**
 * @brief A large picture, for example the background of a page
 *
 * Name its file in `CMakeLists.txt` with `reins_assets()`, and include `reins_assets.h`. The build
 * then makes the picture and defines `asset_<name>`. The members are only for Reins.
 */
struct reins_asset {
	/** Name, for messages in the log. Its file is called `<name>.bin`. */
	const char *name;
	/** Picture in the format of the backend, or NULL if it is not in flash */
	const void *image;
};

/**
 * @brief Name the assets that a page needs, for reins_page::assets
 *
 * The page never loads or frees them, Reins does that.
 *
 * @param ... Pointers to the assets, such as `&asset_kitchen`
 */
#define REINS_ASSETS(...) ((const struct reins_asset *const[]){__VA_ARGS__, NULL})

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_ASSET_H_ */
