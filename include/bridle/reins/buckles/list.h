/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief List component of Buckles.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BUCKLES_LIST_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BUCKLES_LIST_H_

#include <lvgl.h>

#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Rows that the user can select
 * @defgroup buckle_list List
 * @ingroup  buckles
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/**
 * @brief Description of a row
 *
 * It is only needed during the call of buckle_list_add(). Texts are copied, but the
 * strings of `id`, `page` and an image have to stay valid as long as the row exists.
 *
 * Give a title or a value as `title_id` or `value_id`, so that it follows the language. Then
 * the string member is not used.
 */
struct buckle_row {
	/** Id for tests, or NULL */
	const char *id;
	/** What the row is about. It is cut off if it is too long. */
	const char *title;
	/** Symbol such as `LV_SYMBOL_SETTINGS`, pointer to an image, or NULL */
	const void *icon;
	/** Text at the end of the row, for example the current setting, or NULL */
	const char *value;
	/** Page that the row opens, such as `bake/time`, or NULL */
	const char *page;
	/** Function that the row calls, or NULL. It can be combined with `page`. */
	lv_event_cb_t clicked;
	/** For `clicked`, see lv_event_get_user_data() */
	void *user_data;
	/** Icon of the build, see reins_icon, or NULL. Then #icon is not used. */
	const struct reins_icon *icon_id;
	/** Text for #title that follows the language, see reins_lvgl_set_text(), or NULL */
	const struct reins_text *title_id;
	/** Text for #value that follows the language, or NULL */
	const struct reins_text *value_id;
};

/**
 * @brief Create an empty list
 *
 * It is as large as its parent. If the rows do not fit, the list scrolls.
 *
 * @param parent Where to create it
 * @param id     Id for tests, or NULL
 *
 * @return The list, or NULL if there is not enough memory
 */
lv_obj_t *buckle_list_create(lv_obj_t *parent, const char *id);

/**
 * @brief Add a row at the end of a list
 *
 * @param list List
 * @param row  Description of the row
 *
 * @return The row, or NULL if there is not enough memory
 */
lv_obj_t *buckle_list_add(lv_obj_t *list, const struct buckle_row *row);

/**
 * @brief Change the value of a row
 *
 * @param row   Row from buckle_list_add()
 * @param value New string, it is copied. NULL removes the value.
 *
 * @retval 0       On success
 * @retval -ENOMEM There is not enough memory, the row still shows the old value
 */
int buckle_list_set_value(lv_obj_t *row, const char *value);

/**
 * @brief Change the value of a row to a text that follows the language
 *
 * @param row   Row from buckle_list_add()
 * @param value Text
 *
 * @retval 0       On success
 * @retval -ENOMEM There is not enough memory, the row still shows the old value
 */
int buckle_list_set_value_id(lv_obj_t *row, const struct reins_text *value);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BUCKLES_LIST_H_ */
