/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief What a product needs to draw the status bar itself.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_STATUS_BAR_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_STATUS_BAR_H_

#include <lvgl.h>

#include <bridle/reins/backend.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    The look of the status bar
 * @defgroup reins_lvgl_status_bar Drawing the status bar
 * @ingroup  reins_backend_lvgl
 * @since    4.6
 * @version  0.1.0
 *
 * A product that enables @kconfig{CONFIG_REINS_STATUS_BAR_PRODUCT} has to define
 * #reins_lvgl_status_bar.
 * @{
 */

/**
 * @brief A status bar
 *
 * Reins holds the lock of LVGL while it calls these functions. The first one runs in the
 * thread that starts Reins, the other one on the UI thread.
 */
struct reins_lvgl_status_bar {
	/**
	 * @brief Create the content, called once when Reins starts
	 *
	 * @param bar Empty and without any style. It is as wide as the display and
	 *            @kconfig{CONFIG_REINS_STATUS_BAR_HEIGHT} pixels high. Reins shows
	 *            and hides it.
	 *
	 * @return 0 on success, or a negative error code. Reins then stays off.
	 */
	int (*create)(lv_obj_t *bar);

	/**
	 * @brief Update the content, on every page change and when an item has changed
	 *
	 * Ask each item for its text, see reins_status_item_next(). If the bar has a
	 * control, a touch calls reins_backend::action with the action of it. Like a key,
	 * this first ends the editing of a value.
	 *
	 * The bar must not need more widget memory afterwards than before. The memory
	 * check would report this as a mistake of a page. So create all widgets in
	 * `create`, and use lv_label_set_text_static().
	 *
	 * @param bar    The same as in `create`
	 * @param status What to show, only valid during the call
	 */
	void (*show)(lv_obj_t *bar, const struct reins_status *status);

	/**
	 * @brief Tell whether the bar itself has shortened the text of a label
	 *
	 * Optional, only for the shell command `reins fit`. It already notices a text that LVGL
	 * shortens, and one that is cut off. Reins calls this on the UI thread.
	 *
	 * @param label A label of the bar
	 */
	bool (*has_shortened)(const lv_obj_t *label);
};

/** @brief The status bar of this image */
extern const struct reins_lvgl_status_bar reins_lvgl_status_bar;

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_STATUS_BAR_H_ */
