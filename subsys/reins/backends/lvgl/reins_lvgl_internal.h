/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>
#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/page.h>

/** @brief Measured by the memory check, in bytes of the LVGL heap */
struct reins_lvgl_memory {
	/** In use before the container was created */
	size_t before;
	/** In use when the container was still empty */
	size_t empty;
	/** Needed by the content of the page when it became visible */
	size_t content;
	/** In use at that time, by everything */
	size_t shown;
	/** The page before this one has closed later, and something has changed until then */
	bool changed;
};

/** @brief How much of a picture the user sees behind a page, never 0 */
static inline lv_opa_t reins_lvgl_picture_opa(void)
{
	return reins_lvgl_theme.picture_opa != 0 ? reins_lvgl_theme.picture_opa : LV_OPA_10;
}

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
#ifdef CONFIG_REINS_DIALOG
	/** Scrolls if there is nothing else on the side of a direction, only in a dialog */
	lv_obj_t *text;
#endif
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

/** @brief Do not show the focus of this window any more, because another one gets the actions */
void reins_lvgl_focus_hide(struct reins_lvgl_window *window);

/** @brief Delete the group, before the widgets */
void reins_lvgl_focus_delete(struct reins_lvgl_window *window);

/** @brief Get the position of the focus */
uint16_t reins_lvgl_focus_get(const struct reins_lvgl_window *window);

/** @brief Set the focus, to the last element if there are fewer */
void reins_lvgl_focus_set(struct reins_lvgl_window *window, uint16_t position);

/** @brief From now on the dialog gets the actions, not the page */
void reins_lvgl_focus_dialog_show(struct reins_lvgl_window *window, uint16_t position);

/** @brief Tell the widgets of a page that an asset is ready, only with files */
void reins_lvgl_asset_ready(const struct reins_lvgl_window *window,
			    const struct reins_asset *asset);

/** @brief Get the picture of an asset that comes from a file, or NULL if it is not in RAM */
const void *reins_lvgl_asset_image(const struct reins_asset *asset);

#ifdef CONFIG_REINS_ASSETS_FILES

/** @brief Load the assets of a page, before it creates its widgets */
void reins_lvgl_assets_open(const struct reins_lvgl_window *window, const struct reins_page *page);

/** @brief The widgets of the page do not exist any more, so its assets can go */
void reins_lvgl_assets_close(const struct reins_lvgl_window *window);

/** @brief Is there a picture that the user does not see yet? */
bool reins_lvgl_assets_are_loading(void);

/** @brief Get the size of all pictures in RAM in bytes */
size_t reins_lvgl_assets_size(void);

#else

static inline void reins_lvgl_assets_open(const struct reins_lvgl_window *window,
					  const struct reins_page *page)
{
	ARG_UNUSED(window);
	ARG_UNUSED(page);
}

static inline void reins_lvgl_assets_close(const struct reins_lvgl_window *window)
{
	ARG_UNUSED(window);
}

static inline bool reins_lvgl_assets_are_loading(void)
{
	return false;
}

#endif /* CONFIG_REINS_ASSETS_FILES */

/** @brief The page gets the actions again */
void reins_lvgl_focus_dialog_hide(void);

/** @brief Handle an action of the user */
void reins_lvgl_focus_action(reins_action_t action);

/** @brief Get the next widget in the tree below root: children first, then siblings */
lv_obj_t *reins_lvgl_next_in_tree(lv_obj_t *obj, const lv_obj_t *root);

/** @brief Draw all changes. Returns false while something still moves. */
bool reins_lvgl_settle(void);

/** @brief Report everything that the user sees */
void reins_lvgl_describe(reins_element_cb_t callback, void *user_data);

/** @brief Report every visible text that the user cannot read completely */
void reins_lvgl_check_fit(reins_fit_cb_t callback, void *user_data);

#ifdef CONFIG_REINS_DIALOG

/**
 * @brief Prepare the dialogs, before the transitions, so that those stay above them
 *
 * @retval 0       On success
 * @retval -ENOMEM Not enough widget memory
 */
int reins_lvgl_dialog_init(lv_display_t *display);

/** @brief See reins_backend::dialog_show */
bool reins_lvgl_dialog_show(const struct reins_dialog_view *view);

/** @brief See reins_backend::dialog_hide */
void reins_lvgl_dialog_hide(void);

/** @brief See reins_backend::dialog_focus_get */
uint16_t reins_lvgl_dialog_focus_get(void);

/** @brief See reins_backend::dialog_fits */
bool reins_lvgl_dialog_fits(const struct reins_dialog_view *view);

/** @brief Get the box of the visible dialog, or NULL */
lv_obj_t *reins_lvgl_dialog_obj(void);

/** @brief Fit the visible dialog into the display again, after its texts have changed */
void reins_lvgl_dialog_relayout(void);

#else

static inline int reins_lvgl_dialog_init(lv_display_t *display)
{
	return 0;
}

static inline lv_obj_t *reins_lvgl_dialog_obj(void)
{
	return NULL;
}

static inline void reins_lvgl_dialog_relayout(void)
{
}

#endif /* CONFIG_REINS_DIALOG */

#ifdef CONFIG_REINS_STATUS_BAR

/**
 * @brief Create the status bar, hidden, before any page opens
 *
 * @retval 0       On success
 * @retval -ENOMEM Not enough widget memory
 * @return         Or another error of a bar of the product
 */
int reins_lvgl_status_bar_init(lv_display_t *display);

/** @brief Make the container of a page smaller, unless the page hides the bar */
void reins_lvgl_status_bar_leave_space(lv_display_t *display, const struct reins_page *page,
				       lv_obj_t *container);

/** @brief Show the bar with this content, or hide it if this is NULL */
void reins_lvgl_status_bar_show(const struct reins_status *status);

/** @brief Get the bar */
lv_obj_t *reins_lvgl_status_bar_obj(void);

/** @brief Has the status bar itself shortened the text of this label? */
bool reins_lvgl_status_bar_has_shortened(const lv_obj_t *label);

#else

static inline int reins_lvgl_status_bar_init(lv_display_t *display)
{
	return 0;
}

static inline void reins_lvgl_status_bar_leave_space(lv_display_t *display,
						     const struct reins_page *page,
						     lv_obj_t *container)
{
}

static inline bool reins_lvgl_status_bar_has_shortened(const lv_obj_t *label)
{
	ARG_UNUSED(label);

	return false;
}

static inline lv_obj_t *reins_lvgl_status_bar_obj(void)
{
	return NULL;
}

#endif /* CONFIG_REINS_STATUS_BAR */

#ifdef CONFIG_REINS_TRANSITION_NONE

static inline int reins_lvgl_transition_init(lv_display_t *display)
{
	return 0;
}

static inline void reins_lvgl_transition_end(void)
{
}

static inline bool reins_lvgl_transition_is_running(void)
{
	return false;
}

#else

/**
 * @brief Prepare the transitions, after LVGL has found its touch panels
 *
 * @retval 0       On success
 * @retval -ENOMEM Not enough widget memory
 */
int reins_lvgl_transition_init(lv_display_t *display);

/** @brief Is there enough widget memory for a transition? */
bool reins_lvgl_transition_has_memory(void);

/**
 * @brief Start to move from one window to another
 *
 * Both are visible, and the status bar already belongs to the new page. At the end, this calls
 * reins_backend_transition_done().
 */
void reins_lvgl_transition_start(struct reins_lvgl_window *from, struct reins_lvgl_window *to,
				 enum reins_direction direction);

/** @brief Put everything in its place. Does nothing if there is no transition. */
void reins_lvgl_transition_end(void);

/** @brief Is there a transition, so that touch has no effect? */
bool reins_lvgl_transition_is_running(void);

#endif /* CONFIG_REINS_TRANSITION_NONE */

#ifdef CONFIG_REINS_LVGL_TEXT_ROLL

/**
 * @brief Let the right texts roll, and give all others their dots back
 *
 * Call it each time that the focus, the page or the dialog has changed.
 *
 * @param window  What gets the actions, or NULL
 * @param focused Is the focus visible? If not, only a new page or dialog rolls, once.
 * @param opened  Has the window just appeared?
 */
void reins_lvgl_roll_update(const struct reins_lvgl_window *window, bool focused, bool opened);

/** @brief Is this a label that rolls now, or would roll if its text was too long? */
bool reins_lvgl_is_rolling(lv_obj_t *obj);

/**
 * @brief Can the user see the whole text of this label, because it rolls?
 *
 * This is also true if it only rolls while its element has the focus. It says nothing about
 * the length of the text.
 */
bool reins_lvgl_can_roll(const lv_obj_t *label);

/**
 * @brief Put the whole text of a label into it instead of the dots, or the dots back
 *
 * LVGL must not work with the label between the two calls.
 */
void reins_lvgl_swap_dots(lv_obj_t *label);

/**
 * @brief Call reins_lvgl_roll_update() before LVGL draws again
 *
 * @param opened Is there a new page? It also counts as new later, if a dialog or a transition
 *               still hides it.
 */
void reins_lvgl_focus_roll(bool opened);

#else

static inline bool reins_lvgl_is_rolling(lv_obj_t *obj)
{
	ARG_UNUSED(obj);

	return false;
}

static inline bool reins_lvgl_can_roll(const lv_obj_t *label)
{
	ARG_UNUSED(label);

	return false;
}

static inline void reins_lvgl_swap_dots(lv_obj_t *label)
{
	ARG_UNUSED(label);
}

static inline void reins_lvgl_focus_roll(bool opened)
{
	ARG_UNUSED(opened);
}

#endif /* CONFIG_REINS_LVGL_TEXT_ROLL */

#ifdef CONFIG_REINS_LVGL_BAR_GLIDE

/** @brief Let this new widget glide to its values if it is a bar */
void reins_lvgl_glide_add(lv_obj_t *obj);

/** @brief Is this a bar that has not reached its value yet? */
bool reins_lvgl_is_gliding(const lv_obj_t *obj);

/**
 * @brief Does a story have to wait for a bar?
 *
 * Call it again and again while the story waits. A bar with a live value may never stand still,
 * so the answer is no after the time that one glide takes.
 *
 * @param gliding Does any bar glide now?
 */
bool reins_lvgl_wait_for_glide(bool gliding);

#else

static inline void reins_lvgl_glide_add(lv_obj_t *obj)
{
	ARG_UNUSED(obj);
}

static inline bool reins_lvgl_is_gliding(const lv_obj_t *obj)
{
	ARG_UNUSED(obj);

	return false;
}

static inline bool reins_lvgl_wait_for_glide(bool gliding)
{
	ARG_UNUSED(gliding);

	return false;
}

#endif /* CONFIG_REINS_LVGL_BAR_GLIDE */

#ifdef CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK

/** @brief Call before the container of a window is created */
void reins_lvgl_memory_create(struct reins_lvgl_window *window);

/** @brief Call after that, with the other window or NULL if it is not in use */
void reins_lvgl_memory_created(struct reins_lvgl_window *window,
			       const struct reins_lvgl_window *other);

/** @brief Call when the page has opened, before anything else can change */
void reins_lvgl_memory_shown(struct reins_lvgl_window *window);

/** @brief Call after a transition, before the old page closes */
void reins_lvgl_memory_moved(struct reins_lvgl_window *window);

/** @brief Call after the container is deleted. Warns if memory is missing. */
void reins_lvgl_memory_deleted(const struct reins_lvgl_window *window,
			       const struct reins_lvgl_window *other);

/** @brief Call before a dialog is created. Its memory is not part of any page. */
void reins_lvgl_memory_dialog_create(void);

/** @brief Call after that */
void reins_lvgl_memory_dialog_created(void);

/** @brief Call after the dialog is deleted */
void reins_lvgl_memory_dialog_deleted(void);

#else

static inline void reins_lvgl_memory_dialog_create(void)
{
}

static inline void reins_lvgl_memory_dialog_created(void)
{
}

static inline void reins_lvgl_memory_dialog_deleted(void)
{
}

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

static inline void reins_lvgl_memory_moved(struct reins_lvgl_window *window)
{
}

static inline void reins_lvgl_memory_deleted(const struct reins_lvgl_window *window,
					     const struct reins_lvgl_window *other)
{
}

#endif /* CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK */

/** @brief See reins_backend::language_changed */
void reins_lvgl_language_changed(void);

/** @brief Can LVGL allocate this many blocks of this size now? Does not log an error. */
bool reins_lvgl_has_blocks(size_t count, size_t size);

/*
 * More widget memory than LVGL needs to draw, in addition to the widgets. It crashes if it
 * has none for that. The pages of the gallery need up to 1.5 KB on a 64-bit system.
 */
#define REINS_LVGL_DRAW_BLOCKS     6
#define REINS_LVGL_DRAW_BLOCK_SIZE (sizeof(void *) > 4 ? 512 : 320)

/** @brief Color of a role in these colors of a theme, as 0xRRGGBB with a mark, or its default */
uint32_t reins_lvgl_theme_color(const uint32_t *colors, enum reins_lvgl_color_role role);

#endif /* BRIDLE_SUBSYS_REINS_BACKENDS_LVGL_REINS_LVGL_INTERNAL_H_ */
