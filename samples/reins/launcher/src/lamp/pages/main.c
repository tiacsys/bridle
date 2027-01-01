/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The main page is a list of the settings. The first row changes one, the others open a page. */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "lamp/lamp_app.h"

LOG_MODULE_DECLARE(lamp, CONFIG_LAMP_LOG_LEVEL);

REINS_TEXT_DEFINE(lamp_power, "Power");
REINS_TEXT_DEFINE(lamp_on, "On");
REINS_TEXT_DEFINE(lamp_off, "Off");

struct main_page {
	lv_obj_t *power;
};

static const struct reins_text *power_text(void)
{
	return lamp_is_on() ? &lamp_on : &lamp_off;
}

static void switch_power(lv_event_t *event)
{
	struct main_page *page = lv_event_get_user_data(event);
	int ret;

	lamp_switch(!lamp_is_on());
	ret = buckle_list_set_value_id(page->power, power_text());
	if (ret != 0) {
		/* The lamp works, and the row is right again when the page opens next time. */
		LOG_ERR("The row still shows the old value (%d)", ret);
	}
}

static int main_open(struct reins_page_context *ctx)
{
	struct main_page *page = ctx->state;
	const struct lamp *lamp = REINS_APP_STATE(lamp, ctx);
	char brightness[16];
	/* The first row calls a function, and the other two open a page. */
	const struct buckle_row power_row = {
		.id = "power",
		.title_id = &lamp_power,
		.icon_id = &symbol_power_settings_new,
		.value_id = power_text(),
		.clicked = switch_power,
		.user_data = page,
	};
	const struct buckle_row others[] = {
		{
			.id = "brightness",
			.title_id = &lamp_brightness,
			.icon_id = &symbol_visibility,
			.value = brightness,
			.page = "lamp/brightness",
		},
		{
			.id = "color",
			.title_id = &lamp_color,
			.icon_id = &symbol_water_drop,
			.value_id = lamp_colors[lamp->color].name,
			.page = "lamp/color",
		},
	};
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	page->power = buckle_list_add(list, &power_row);
	if (page->power == NULL) {
		return -ENOMEM;
	}

	snprintk(brightness, sizeof(brightness), "%d %%", lamp->brightness);
	ARRAY_FOR_EACH_PTR(others, row) {
		if (buckle_list_add(list, row) == NULL) {
			return -ENOMEM;
		}
	}

	return 0;
}

REINS_PAGE_DEFINE(lamp, main, &lamp_title, struct main_page, .open = main_open);
