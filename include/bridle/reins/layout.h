/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Ready-made layouts for pages.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_LAYOUT_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_LAYOUT_H_

#include <stddef.h>

#include <lvgl.h>

#include <bridle/reins/buckles/button_bar.h>
#include <bridle/reins/page.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Ready-made layouts for pages
 * @defgroup reins_layout Layouts
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 *
 * A page calls one of these functions once, at the start of `open`. The layout fills the
 * container of the page. If there is no other way back, it adds a button for that at the
 * bottom, see reins_needs_back_button(). Without any button, there is no bar at the bottom.
 *
 * They need @kconfig{CONFIG_REINS_LAYOUTS}.
 * @{
 */

/**
 * @brief A page that is a list
 *
 * Add the rows with buckle_list_add().
 *
 * @param ctx The open page
 *
 * @return The empty list, or NULL if there is not enough memory
 */
lv_obj_t *reins_layout_list(const struct reins_page_context *ctx);

/**
 * @brief A page with free space, and one or two buttons below it
 *
 * If the content is higher than the space, it scrolls.
 *
 * @param ctx     The open page
 * @param buttons Descriptions of the buttons, from the start to the end
 * @param count   Number of buttons, up to #BUCKLE_BUTTON_BAR_MAX
 *
 * @return The container for the content, or NULL if there is not enough memory or if there
 *         are too many buttons
 */
lv_obj_t *reins_layout_content(const struct reins_page_context *ctx,
			       const struct buckle_button *buttons, size_t count);

/**
 * @brief A page with nothing but free space
 *
 * The container has no padding, so the content can reach the edges of the display.
 *
 * @param ctx The open page
 *
 * @return The container for the content, or NULL if there is not enough memory
 */
lv_obj_t *reins_layout_plain(const struct reins_page_context *ctx);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_LAYOUT_H_ */
