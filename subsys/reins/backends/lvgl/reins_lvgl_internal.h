/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_

#include <stdbool.h>
#include <stddef.h>

#include <lvgl.h>

#include <bridle/reins/page.h>

/** @brief Measured by the memory check, in bytes of the LVGL heap */
struct reins_lvgl_memory {
	/** In use before the container was created */
	size_t before;
	/** In use when the container was still empty */
	size_t empty;
	/** Needed by the content of the page when it became visible */
	size_t content;
};

/** @brief The container of an open page */
struct reins_lvgl_window {
	/** Page, or NULL if this window is not in use */
	const struct reins_page *page;
	lv_obj_t *obj;
	/** The page has opened without an error */
	bool shown;
	struct reins_lvgl_memory memory;
};

/**
 * @brief Set the theme of a display
 *
 * @retval 0       On success
 * @retval -EINVAL The theme has no color or no font for a role
 * @retval -ENOMEM Not enough widget memory
 */
int reins_lvgl_theme_init(lv_display_t *display);

#ifdef CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK

/** @brief Call before the container of a window is created */
void reins_lvgl_memory_create(struct reins_lvgl_window *window);

/** @brief Call after that, with the other window or NULL if it is not in use */
void reins_lvgl_memory_created(struct reins_lvgl_window *window,
			       const struct reins_lvgl_window *other);

/** @brief Call when the window becomes visible */
void reins_lvgl_memory_shown(struct reins_lvgl_window *window);

/** @brief Call after the container is deleted. Warns if memory is missing. */
void reins_lvgl_memory_deleted(const struct reins_lvgl_window *window,
			       const struct reins_lvgl_window *other);

#else

static inline void reins_lvgl_memory_create(struct reins_lvgl_window *window)
{
}

static inline void reins_lvgl_memory_created(struct reins_lvgl_window *window,
					     const struct reins_lvgl_window *other)
{
}

static inline void reins_lvgl_memory_shown(struct reins_lvgl_window *window)
{
}

static inline void reins_lvgl_memory_deleted(const struct reins_lvgl_window *window,
					     const struct reins_lvgl_window *other)
{
}

#endif /* CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK */

#endif /* BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_ */
