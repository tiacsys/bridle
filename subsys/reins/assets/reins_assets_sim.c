/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Nobody can copy files to the simulator, so it writes them itself before Reins starts. */

#include <errno.h>
#include <stddef.h>

#include <zephyr/fs/fs.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>

#include "reins_assets_sim.h"

LOG_MODULE_REGISTER(reins_assets, LOG_LEVEL_INF);

int reins_assets_sim_write(const char *name, const void *data, size_t size)
{
	char path[CONFIG_REINS_ASSETS_PATH_SIZE];
	struct fs_file_t file;
	ssize_t written;
	int ret;

	(void)snprintk(path, sizeof(path), "%s/%s.bin", CONFIG_REINS_ASSETS_PATH, name);
	fs_file_t_init(&file);
	ret = fs_open(&file, path, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);
	if (ret != 0) {
		return ret;
	}
	written = fs_write(&file, data, size);
	ret = fs_close(&file);
	if (written < 0) {
		return (int)written;
	}

	return (size_t)written == size ? ret : -ENOSPC;
}

static int write_all(void)
{
	/* If the folder is already there, this fails, and that is fine. */
	(void)fs_mkdir(CONFIG_REINS_ASSETS_PATH);

	for (const struct reins_assets_sim_file *file = reins_assets_sim_files; file->name != NULL;
	     file++) {
		int ret = reins_assets_sim_write(file->name, file->data, file->size);

		if (ret != 0) {
			LOG_ERR("No file for the asset %s (%d)", file->name, ret);
		}
	}

	return 0;
}

/* After the file system, and before Reins opens the first page */
SYS_INIT(write_all, APPLICATION, 0);
