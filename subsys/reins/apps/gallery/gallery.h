/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_APPS_GALLERY_GALLERY_H_
#define BRIDLE_SUBSYS_REINS_APPS_GALLERY_GALLERY_H_

/**
 * @brief More widget memory than the gallery needs for one of its own parts
 *
 * A part is what a page adds between two calls of reins_lvgl_has_memory(): a few small
 * widgets. The components of Buckles check the memory themselves.
 */
#define GALLERY_PART_SIZE (sizeof(void *) > 4 ? 2048 : 1280)

#endif /* BRIDLE_SUBSYS_REINS_APPS_GALLERY_GALLERY_H_ */
