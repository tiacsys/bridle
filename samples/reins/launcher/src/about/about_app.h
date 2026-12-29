/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* What the pages of the about app share */

#ifndef ABOUT_APP_H_
#define ABOUT_APP_H_

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/text.h>

REINS_TEXT_DECLARE(about_title);
REINS_TEXT_DECLARE(about_license);

/**
 * @brief Add a text that uses the whole width, with as many lines as it needs
 *
 * @return The label, or NULL if there is not enough widget memory
 */
lv_obj_t *about_add_text(lv_obj_t *parent, const char *id);

#endif /* ABOUT_APP_H_ */
