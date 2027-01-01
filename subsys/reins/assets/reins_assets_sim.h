/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_ASSETS_REINS_ASSETS_SIM_H_
#define BRIDLE_SUBSYS_REINS_ASSETS_REINS_ASSETS_SIM_H_

#include <stddef.h>

/** @brief The content of a file */
struct reins_assets_sim_file {
	/** Name of the asset, or NULL after the last one */
	const char *name;
	const void *data;
	size_t size;
};

/** @brief The files of all assets, made by the build */
extern const struct reins_assets_sim_file reins_assets_sim_files[];

/**
 * @brief Write the file of an asset, also from a test
 *
 * @return 0 on success, or a negative error code
 */
int reins_assets_sim_write(const char *name, const void *data, size_t size);

#endif /* BRIDLE_SUBSYS_REINS_ASSETS_REINS_ASSETS_SIM_H_ */
