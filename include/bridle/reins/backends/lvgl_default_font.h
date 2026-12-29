/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Included by LVGL itself, see CONFIG_LV_FONT_CUSTOM_INCLUDE. It makes the normal
 * font of the theme the default font of LVGL.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_DEFAULT_FONT_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_DEFAULT_FONT_H_

/* LVGL puts this where the type of a font is known. */
#define LV_FONT_CUSTOM_DECLARE const lv_font_t *reins_lvgl_default_font(void);

/* LVGL has already chosen Montserrat 14 when it includes this. */
#undef LV_FONT_DEFAULT
#define LV_FONT_DEFAULT reins_lvgl_default_font()

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_DEFAULT_FONT_H_ */
