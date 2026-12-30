/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Widgets and their places, for all pages of the oven app that use LVGL. A function that creates
 * a widget returns NULL if there is not enough widget memory.
 */

#ifndef OVEN_WIDGETS_H_
#define OVEN_WIDGETS_H_

#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/text.h>

/**
 * @brief Divide a page into rows and three columns
 *
 * The parts of a page are below each other and share the height, so they fit on small displays,
 * too. Buttons with a text are in a line of their own, see oven_add_line().
 *
 * @param container Container of the page
 * @param rows      Heights as LVGL needs them, they have to stay valid
 */
void oven_set_grid(lv_obj_t *container, const int32_t *rows);

/** @brief Put a part into a row that it does not share */
void oven_put_in_row(lv_obj_t *obj, int row);

/** @brief Put a button into a column, at the start, in the center or at the end */
void oven_put_button(lv_obj_t *button, lv_grid_align_t side, int column, int row);

/** @brief Add a label with a font and a color of the theme */
lv_obj_t *oven_add_label(lv_obj_t *parent, enum reins_lvgl_font_role font,
			 enum reins_lvgl_color_role color);

/**
 * @brief Add a button with a label
 *
 * @param parent  Parent
 * @param string  Label that is the same in all languages, only used if `text` is NULL
 * @param text    Label in the current language, or NULL
 * @param clicked Called when the button is pressed
 * @param data    User data of the event
 */
lv_obj_t *oven_add_button(lv_obj_t *parent, const char *string, const struct reins_text *text,
			  lv_event_cb_t clicked, void *data);

/**
 * @brief Add a button that goes on while a finger holds it
 *
 * With a key or an encoder, each press counts once, also a long one.
 *
 * @param parent  Parent
 * @param string  Label that is the same in all languages
 * @param pressed Called once for a short press, and again and again while a finger stays
 * @param data    User data of the event
 */
lv_obj_t *oven_add_repeat_button(lv_obj_t *parent, const char *string, lv_event_cb_t pressed,
				 void *data);

/**
 * @brief Add a line for parts that are next to each other
 *
 * If they do not fit, because a language needs longer texts, the line gets a second row.
 *
 * @param parent Parent
 * @param place  Where the parts are if there is space left
 */
lv_obj_t *oven_add_line(lv_obj_t *parent, lv_flex_align_t place);

/** @brief Add a line across a bar, so the cook sees how far the oven is from its target */
lv_obj_t *oven_add_mark(lv_obj_t *bar);

#endif /* OVEN_WIDGETS_H_ */
