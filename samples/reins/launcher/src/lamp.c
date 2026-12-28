/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * An app with a list on its main page. The other two pages change one setting each.
 * There is no real lamp, the app only remembers the settings.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

LOG_MODULE_REGISTER(lamp, CONFIG_LAMP_LOG_LEVEL);

#define BRIGHTNESS_MAX  100
#define BRIGHTNESS_MIN  10
#define BRIGHTNESS_STEP 10

REINS_TEXT_DEFINE(lamp_title, "Lamp");
REINS_TEXT_DEFINE(lamp_power, "Power");
REINS_TEXT_DEFINE(lamp_on, "On");
REINS_TEXT_DEFINE(lamp_off, "Off");
REINS_TEXT_DEFINE(lamp_brightness, "Brightness");
REINS_TEXT_DEFINE(lamp_lighter, "Lighter");
REINS_TEXT_DEFINE(lamp_darker, "Darker");
REINS_TEXT_DEFINE(lamp_color, "Color");
REINS_TEXT_DEFINE(lamp_current, "Current", "marks the color that the lamp has now");
REINS_TEXT_DEFINE(lamp_white, "White");
REINS_TEXT_DEFINE(lamp_yellow, "Yellow");
REINS_TEXT_DEFINE(lamp_red, "Red");
REINS_TEXT_DEFINE(lamp_green, "Green");
REINS_TEXT_DEFINE(lamp_blue, "Blue");
REINS_TEXT_DEFINE(lamp_violet, "Violet");

static const struct color {
	const char *id;
	const struct reins_text *name;
} colors[] = {
	{"white", &lamp_white}, {"yellow", &lamp_yellow}, {"red", &lamp_red},
	{"green", &lamp_green}, {"blue", &lamp_blue},     {"violet", &lamp_violet},
};

/* App state. It starts with zeros: off, as bright as possible, in the first color. */
struct lamp {
	bool on;
	/* How much darker than the maximum */
	int dimmed;
	size_t color;
};

/*
 * Main page: the settings
 */

struct main_page {
	struct lamp *lamp;
	lv_obj_t *power;
};

static const char *power_text(const struct lamp *lamp)
{
	return reins_text(lamp->on ? &lamp_on : &lamp_off);
}

static void switch_power(lv_event_t *event)
{
	struct main_page *page = lv_event_get_user_data(event);

	page->lamp->on = !page->lamp->on;
	LOG_INF("The lamp is %s", page->lamp->on ? "on" : "off");
	(void)buckle_list_set_value(page->power, power_text(page->lamp));
}

static int main_open(struct reins_page_context *ctx)
{
	struct main_page *page = ctx->state;
	struct lamp *lamp = ctx->app_state;
	char brightness[16];
	/* The first row calls a function, and the other two open a page. */
	const struct buckle_row power = {
		.id = "power",
		.title = reins_text(&lamp_power),
		.icon = LV_SYMBOL_POWER,
		.value = power_text(lamp),
		.clicked = switch_power,
		.user_data = page,
	};
	const struct buckle_row others[] = {
		{
			.id = "brightness",
			.title = reins_text(&lamp_brightness),
			.icon = LV_SYMBOL_EYE_OPEN,
			.value = brightness,
			.page = "lamp/brightness",
		},
		{
			.id = "color",
			.title = reins_text(&lamp_color),
			.icon = LV_SYMBOL_TINT,
			.value = reins_text(colors[lamp->color].name),
			.page = "lamp/color",
		},
	};
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	page->lamp = lamp;
	page->power = buckle_list_add(list, &power);
	if (page->power == NULL) {
		return -ENOMEM;
	}

	snprintk(brightness, sizeof(brightness), "%d %%", BRIGHTNESS_MAX - lamp->dimmed);
	ARRAY_FOR_EACH_PTR(others, row) {
		if (buckle_list_add(list, row) == NULL) {
			return -ENOMEM;
		}
	}

	return 0;
}

/*
 * Brightness page: a number and two buttons
 */

struct brightness_page {
	struct lamp *lamp;
	lv_obj_t *number;
};

static void change_brightness(struct brightness_page *page, int step)
{
	page->lamp->dimmed = CLAMP(page->lamp->dimmed - step, 0, BRIGHTNESS_MAX - BRIGHTNESS_MIN);
	lv_label_set_text_fmt(page->number, "%d %%", BRIGHTNESS_MAX - page->lamp->dimmed);
}

static void darker(lv_event_t *event)
{
	change_brightness(lv_event_get_user_data(event), -BRIGHTNESS_STEP);
}

static void lighter(lv_event_t *event)
{
	change_brightness(lv_event_get_user_data(event), BRIGHTNESS_STEP);
}

static int brightness_open(struct reins_page_context *ctx)
{
	struct brightness_page *page = ctx->state;
	const struct buckle_button buttons[] = {
		{
			.id = "darker",
			.title = reins_text(&lamp_darker),
			.clicked = darker,
			.user_data = page,
		},
		{
			.id = "lighter",
			.title = reins_text(&lamp_lighter),
			.clicked = lighter,
			.user_data = page,
		},
	};
	lv_obj_t *content = reins_layout_content(ctx, buttons, ARRAY_SIZE(buttons));

	if (content == NULL) {
		return -ENOMEM;
	}

	page->lamp = ctx->app_state;
	page->number = lv_label_create(content);
	if (page->number == NULL) {
		return -ENOMEM;
	}
	reins_lvgl_set_id(page->number, "brightness");
	lv_obj_set_style_text_font(page->number, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
	lv_obj_center(page->number);
	change_brightness(page, 0);

	return 0;
}

static void brightness_close(struct reins_page_context *ctx)
{
	const struct brightness_page *page = ctx->state;

	LOG_INF("Brightness %d %%", BRIGHTNESS_MAX - page->lamp->dimmed);
}

/*
 * Color page: select one of a list
 */

static void select_color(lv_event_t *event)
{
	struct lamp *lamp = lv_event_get_user_data(event);

	/* The rows have the same order as the colors. */
	lamp->color = lv_obj_get_index(lv_event_get_target_obj(event));
	LOG_INF("Color %s", colors[lamp->color].id);
	reins_back();
}

static int color_open(struct reins_page_context *ctx)
{
	struct lamp *lamp = ctx->app_state;
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	ARRAY_FOR_EACH_PTR(colors, color) {
		bool current = color == &colors[lamp->color];
		const struct buckle_row row = {
			.id = color->id,
			.title = reins_text(color->name),
			.value = current ? reins_text(&lamp_current) : NULL,
			.clicked = select_color,
			.user_data = lamp,
		};

		if (buckle_list_add(list, &row) == NULL) {
			return -ENOMEM;
		}
	}

	return 0;
}

REINS_APP_DEFINE(lamp, &lamp_title, "main", struct lamp, .order = CONFIG_LAMP_ORDER,
		 .hidden = IS_ENABLED(CONFIG_LAMP_HIDDEN));

REINS_PAGE_DEFINE(lamp, main, &lamp_title, struct main_page, .open = main_open);
REINS_PAGE_DEFINE(lamp, brightness, &lamp_brightness, struct brightness_page,
		  .open = brightness_open, .close = brightness_close);
REINS_PAGE_DEFINE(lamp, color, &lamp_color, struct reins_no_state, .open = color_open);
