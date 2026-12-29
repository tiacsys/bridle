/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_BUCKLES_BUCKLES_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_BUCKLES_BUCKLES_INTERNAL_H_

#include <lvgl.h>

/** @brief Smallest height and width of everything that a finger has to hit, in pixels */
#define BUCKLES_TOUCH_SIZE 44

/** @brief Space between parts. The frame of the focus in Chestnut needs 6 pixels. */
#define BUCKLES_GAP 8

/**
 * @brief More widget memory than any single part needs, not counting its texts
 *
 * A part is a container, a row or a button, with everything in it. The test suite
 * "buckles" checks that this is enough.
 */
#define BUCKLES_PART_SIZE (sizeof(void *) > 4 ? 2048 : 1280)

/** @brief Create a transparent container without padding. NULL if there is no memory. */
lv_obj_t *buckles_container(lv_obj_t *parent, const char *id);

/** @brief Create a text of one line that ends with "..." if it is too long. Or NULL. */
lv_obj_t *buckles_line(lv_obj_t *parent, const char *text);

#endif /* BRIDLE_SUBSYS_REINS_BUCKLES_BUCKLES_INTERNAL_H_ */
