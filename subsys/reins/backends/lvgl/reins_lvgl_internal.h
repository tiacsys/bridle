/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_

#include <stdbool.h>
#include <stddef.h>

#include <lvgl.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>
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
	/** Widgets that can have the focus */
	lv_group_t *group;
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

/**
 * @brief Prepare keys and focus, after LVGL has found its touch panels
 *
 * @retval 0       On success
 * @retval -ENOMEM Not enough widget memory
 */
int reins_lvgl_focus_init(lv_display_t *display);

/**
 * @brief Create the group of a window, before the page creates its widgets
 *
 * @retval 0       On success
 * @retval -ENOMEM Not enough widget memory
 */
int reins_lvgl_focus_create(struct reins_lvgl_window *window);

/** @brief Call when the window becomes visible, from now on it gets the actions */
void reins_lvgl_focus_show(struct reins_lvgl_window *window);

/** @brief Delete the group, before the widgets */
void reins_lvgl_focus_delete(struct reins_lvgl_window *window);

/** @brief Get the position of the focus */
uint16_t reins_lvgl_focus_get(const struct reins_lvgl_window *window);

/** @brief Set the focus, to the last element if there are fewer */
void reins_lvgl_focus_set(struct reins_lvgl_window *window, uint16_t position);

/** @brief Handle an action of the user */
void reins_lvgl_focus_action(reins_action_t action);

/** @brief Get the next widget in the tree below root: children first, then siblings */
lv_obj_t *reins_lvgl_next_in_tree(lv_obj_t *obj, const lv_obj_t *root);

/** @brief Draw all changes. Returns false while something still moves. */
bool reins_lvgl_settle(void);

/** @brief Report everything that the user sees */
void reins_lvgl_describe(reins_element_cb_t callback, void *user_data);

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
