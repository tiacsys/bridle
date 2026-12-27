/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Files on the PC. The simulator compiles these functions with the C library of the PC. */

#ifndef BRIDLE_SUBSYS_REINS_REINS_CAPTURE_BOTTOM_H_
#define BRIDLE_SUBSYS_REINS_REINS_CAPTURE_BOTTOM_H_

#include <stddef.h>

/** @brief Create a file, returns NULL on an error */
void *reins_capture_open_bottom(const char *path);

/** @brief Write to it, returns 0 on success */
int reins_capture_write_bottom(void *file, const void *data, size_t size);

/** @brief Close it, returns 0 on success */
int reins_capture_close_bottom(void *file);

#endif /* BRIDLE_SUBSYS_REINS_REINS_CAPTURE_BOTTOM_H_ */
