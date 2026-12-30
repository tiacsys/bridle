/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief What a theme for the LVGL backend has to provide.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_THEME_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_THEME_H_

#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Writing a theme, not meant for apps
 * @defgroup reins_lvgl_theme LVGL themes
 * @ingroup  reins_backend_lvgl
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/**
 * @brief Color of a theme
 *
 * It also marks the color as set, so that Reins can find forgotten ones.
 *
 * @param rgb Color as 0xRRGGBB
 */
#define REINS_LVGL_RGB(rgb) (UINT32_C(0xff000000) | (rgb))

/**
 * @brief A theme
 *
 * It needs a font for each role, and a color for each role that is not optional. If one
 * is missing, Reins writes an error to the log at startup and stays off.
 *
 * All functions are optional. They run on the UI thread, apart from `init`.
 */
struct reins_lvgl_theme {
	/**
	 * Array with one color for each role, of the size #REINS_LVGL_COLOR_COUNT, made
	 * with REINS_LVGL_RGB()
	 */
	const uint32_t *colors;

	/** Array with one font for each role, of the size #REINS_LVGL_FONT_COUNT */
	const lv_font_t *const *fonts;

	/**
	 * Array with one space in pixels for each role, of the size
	 * #REINS_LVGL_SPACING_COUNT. A role with 0 has its default. Without the array, all
	 * roles have it.
	 */
	const uint8_t *spacing;

	/**
	 * How much of a picture the user sees behind the content of a page, from 1 to
	 * `LV_OPA_COVER`. The color of the background covers the rest, so that all texts are
	 * easy to read, see reins_lvgl_check_picture_contrast(). With 0, it is `LV_OPA_10`.
	 */
	lv_opa_t picture_opa;

	/**
	 * @brief Prepare the styles, called once before any widget is styled
	 *
	 * To build on a theme of LVGL, make it the parent of `theme` with
	 * lv_theme_set_parent().
	 *
	 * @param display The display
	 * @param theme   The LVGL theme that calls `apply`
	 *
	 * @return 0 on success, or a negative error code. Reins then stays off.
	 */
	int (*init)(lv_display_t *display, lv_theme_t *theme);

	/**
	 * @brief Add styles to a new widget, after those of the parent theme
	 *
	 * This includes the styles for its states, such as `LV_STATE_PRESSED`. How
	 * the user sees which widget is active is also up to the theme, with
	 * the states `LV_STATE_FOCUS_KEY` and `LV_STATE_EDITED`.
	 *
	 * @param obj The widget. A screen has no parent.
	 */
	void (*apply)(lv_obj_t *obj);

	/**
	 * @brief Style the container of a page, after `apply`
	 *
	 * Reins sets the size of the container after that.
	 *
	 * @param container The container
	 */
	void (*page)(lv_obj_t *container);

#if defined(CONFIG_REINS_LVGL_DIALOG_EFFECTS) || defined(__DOXYGEN__)
	/**
	 * @brief Change the look of a dialog, for example with a shadow
	 *
	 * Both widgets already have the plain look of Reins, as local styles. Change it with
	 * the functions `lv_obj_set_style_...()`, but not the size or the position.
	 *
	 * Reins does not call this if there is little widget memory. If there is not enough
	 * to draw a shadow, Reins creates the dialog again without this call. So the plain
	 * look must also fit to the theme.
	 *
	 * Reins can call this several times for one dialog, and also for a dialog that never
	 * appears. So only set styles, and do not keep the pointers.
	 *
	 * The theme has to select @kconfig{CONFIG_REINS_LVGL_DIALOG_EFFECTS}.
	 *
	 * @param cover What is between the page and the box, as large as the page, or as the
	 *              display for a system dialog. To blur the page, blur the backdrop of
	 *              this widget.
	 * @param box   The surface with the text and the buttons
	 */
	void (*dialog)(lv_obj_t *cover, lv_obj_t *box);
#endif
};

/**
 * @brief The theme of this image
 *
 * Each theme defines this symbol, so there is always exactly one.
 */
extern const struct reins_lvgl_theme reins_lvgl_theme;

/**
 * @brief The fonts of Chestnut
 *
 * The product defines them if it disables
 * `CONFIG_REINS_LVGL_THEME_CHESTNUT_MONTSERRAT`.
 */
extern const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT];

/**
 * @brief Get the contrast of two colors
 *
 * This is the contrast ratio of WCAG 2, from 100 for equal colors to 2100 for black and
 * white. The value counts for all displays: if the colors of RGB565 have less contrast,
 * this is the result.
 *
 * Needs @kconfig{CONFIG_REINS_LVGL_CONTRAST}.
 *
 * @param a One color
 * @param b The other color
 *
 * @return The contrast in hundredths, so 450 means 4.5 to 1
 */
int reins_lvgl_contrast(lv_color_t a, lv_color_t b);

/**
 * @brief Check that the user can read everything in the colors of a theme
 *
 * It checks all pairs of roles that Reins, Buckles and the samples draw on each other. Text
 * needs a contrast of 4.5, large text and frames need 3. The log gets a warning for each
 * pair that has less. The colors that a theme mixes itself, for example for a pressed
 * button, are not included.
 *
 * Needs @kconfig{CONFIG_REINS_LVGL_CONTRAST}. Meant for a test, in any thread.
 *
 * @param colors The colors of the theme, see reins_lvgl_theme::colors
 *
 * @return Number of pairs with too little contrast, 0 if all are good
 */
int reins_lvgl_check_contrast(const uint32_t *colors);

/**
 * @brief Check that the user can read the visible dialog, whatever page is behind it
 *
 * If a theme makes the box of a dialog translucent, the page changes the color behind the text.
 * This checks all colors that Reins draws on a surface, over a white and over a black page. The
 * log gets a warning for each color with too little contrast.
 *
 * It checks the visible widgets, so also a dialog that is plain because there was too little
 * widget memory for the effects. It only reads `bg_color` and `bg_opa` of the cover and the box,
 * not a gradient, `opa` or `recolor`.
 *
 * Needs @kconfig{CONFIG_REINS_LVGL_CONTRAST}. Meant for a test, in any thread that does not hold
 * another lock.
 *
 * @return Number of pairs with too little contrast, 0 if all are good
 * @retval -ENOENT if no dialog is visible
 */
int reins_lvgl_check_dialog_contrast(void);

/**
 * @brief Check that the user can read a page, whatever picture is behind it
 *
 * It checks all colors that Reins draws on the background, over a white and over a black picture.
 * The log gets a warning for each color with too little contrast.
 *
 * Needs @kconfig{CONFIG_REINS_LVGL_CONTRAST}. Meant for a test, in any thread.
 *
 * @param colors The colors of the theme, see reins_lvgl_theme::colors
 * @param opa    See reins_lvgl_theme::picture_opa
 *
 * @return Number of pairs with too little contrast, 0 if all are good
 */
int reins_lvgl_check_picture_contrast(const uint32_t *colors, lv_opa_t opa);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_THEME_H_ */
