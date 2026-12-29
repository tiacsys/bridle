/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Button bar component of Buckles.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BUCKLES_BUTTON_BAR_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BUCKLES_BUTTON_BAR_H_

#include <stddef.h>

#include <lvgl.h>

#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    One or two buttons at the bottom of a page
 * @defgroup buckle_button_bar Button bar
 * @ingroup  buckles
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @brief Largest number of buttons, not counting the one that leads back */
#define BUCKLE_BUTTON_BAR_MAX 2

/**
 * @brief Description of a button
 *
 * Give the title as `title_id`, so that it follows the language. Then `title` is not used.
 */
struct buckle_button {
	/** Id for tests, or NULL. The string has to stay valid. */
	const char *id;
	/** What the button does. It is copied, and cut off if it is too long. */
	const char *title;
	/** Function that the button calls */
	lv_event_cb_t clicked;
	/** For `clicked`, see lv_event_get_user_data() */
	void *user_data;
	/** Text for #title that follows the language, see reins_lvgl_set_text(), or NULL */
	const struct reins_text *title_id;
};

/** @brief Description of a bar, only needed during the call of buckle_button_bar_create() */
struct buckle_button_bar {
	/** Id for tests, or NULL. The string has to stay valid. */
	const char *id;
	/** The buttons, from the start to the end */
	const struct buckle_button *buttons;
	/** Number of buttons, up to #BUCKLE_BUTTON_BAR_MAX */
	size_t count;
	/**
	 * Function of an additional button with an arrow at the start, or NULL. Its id is
	 * "back". A page with a layout does not need this, the layout adds the button.
	 */
	lv_event_cb_t back;
};

/**
 * @brief Create a button bar
 *
 * The bar is as wide as its parent, and the buttons share the space.
 *
 * @param parent Where to create it
 * @param bar    Description of the bar
 *
 * @return The bar, or NULL if there is not enough memory or if there are too many buttons
 */
lv_obj_t *buckle_button_bar_create(lv_obj_t *parent, const struct buckle_button_bar *bar);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BUCKLES_BUTTON_BAR_H_ */
