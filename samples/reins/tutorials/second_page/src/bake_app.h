/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The code of the tutorial "A second page", see the documentation of Reins. */

#ifndef BAKE_APP_H_
#define BAKE_APP_H_

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

/* App state, it survives page changes. */
struct bake {
	int target;
	int minutes;
};

REINS_APP_DECLARE(bake, struct bake);

REINS_TEXT_DECLARE(bake_title);
REINS_TEXT_DECLARE(bake_time);

/* Only these functions change the values, so the limits are in one place. */
void bake_change_target(struct bake *bake, int step);
void bake_change_minutes(struct bake *bake, int step);

/* Widgets that both pages use */
lv_obj_t *bake_add_value(lv_obj_t *parent);
lv_obj_t *bake_add_button(lv_obj_t *parent, const struct reins_text *text, lv_event_cb_t clicked,
			  void *data);

#endif /* BAKE_APP_H_ */
