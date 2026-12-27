/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>

#include "reins_capture_bottom.h"

void *reins_capture_open_bottom(const char *path)
{
	return fopen(path, "wb");
}

int reins_capture_write_bottom(void *file, const void *data, size_t size)
{
	return fwrite(data, 1, size, file) == size ? 0 : -1;
}

int reins_capture_close_bottom(void *file)
{
	return fclose(file);
}
