/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The place of the status bar on the screen. What is in it comes from the folder
 * status_bars, or from the product.
 */

#include <errno.h>

#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_status_bar.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* More widget memory than the empty bar needs */
#define EMPTY_SIZE (sizeof(void *) > 4 ? 1024 : 640)

static lv_obj_t *bar;

int reins_lvgl_status_bar_init(lv_display_t *display)
{
	int ret;

	if (!reins_lvgl_has_memory(EMPTY_SIZE)) {
		return -ENOMEM;
	}

	bar = lv_obj_create(lv_display_get_screen_active(display));
	if (bar == NULL) {
		return -ENOMEM;
	}
	lv_obj_remove_style_all(bar);
	lv_obj_set_scrollable(bar, false);
	lv_obj_set_size(bar, LV_PCT(100), CONFIG_REINS_STATUS_BAR_HEIGHT);
	lv_obj_set_hidden(bar, true);

	ret = reins_lvgl_status_bar.create(bar);
	if (ret != 0) {
		lv_obj_delete(bar);
	}

	return ret;
}

void reins_lvgl_status_bar_leave_space(lv_display_t *display, const struct reins_page *page,
				       lv_obj_t *container)
{
	int32_t top = page->hide_status_bar ? 0 : CONFIG_REINS_STATUS_BAR_HEIGHT;

	/* Set both in any case. For the memory check, all containers need the same memory. */
	lv_obj_set_y(container, top);
	lv_obj_set_height(container, lv_display_get_vertical_resolution(display) - top);
}

void reins_lvgl_status_bar_show(const struct reins_status *status)
{
	if (status != NULL) {
		reins_lvgl_status_bar.show(bar, status);
	}
	lv_obj_set_hidden(bar, status == NULL);
}

bool reins_lvgl_status_bar_has_shortened(const lv_obj_t *label)
{
	const lv_obj_t *obj = label;

	while (obj != NULL && obj != bar) {
		obj = lv_obj_get_parent(obj);
	}

	return obj != NULL && reins_lvgl_status_bar.has_shortened != NULL &&
	       reins_lvgl_status_bar.has_shortened(label);
}

lv_obj_t *reins_lvgl_status_bar_obj(void)
{
	return bar;
}
