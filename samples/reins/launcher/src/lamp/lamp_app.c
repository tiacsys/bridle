/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The lamp app without its pages, see lamp_app.h. There is no real lamp, the app only remembers
 * the settings. While the lamp is on, the status bar says so on every page of the device.
 */

#include <zephyr/logging/log.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "lamp_app.h"

/* The files of the pages use this log module, too. */
LOG_MODULE_REGISTER(lamp, CONFIG_LAMP_LOG_LEVEL);

/* In percent */
#define BRIGHTNESS_MIN 10
#define BRIGHTNESS_MAX 100

REINS_TEXT_DEFINE(lamp_title, "Lamp");
REINS_TEXT_DEFINE(lamp_status, "Lamp on", "short, for the status bar");
REINS_TEXT_DEFINE(lamp_brightness, "Brightness");
REINS_TEXT_DEFINE(lamp_color, "Color");
REINS_TEXT_DEFINE(lamp_white, "White");
REINS_TEXT_DEFINE(lamp_yellow, "Yellow");
REINS_TEXT_DEFINE(lamp_red, "Red");
REINS_TEXT_DEFINE(lamp_green, "Green");
REINS_TEXT_DEFINE(lamp_blue, "Blue");
REINS_TEXT_DEFINE(lamp_violet, "Violet");

const struct lamp_color lamp_colors[LAMP_COLORS] = {
	{"white", &lamp_white}, {"yellow", &lamp_yellow}, {"red", &lamp_red},
	{"green", &lamp_green}, {"blue", &lamp_blue},     {"violet", &lamp_violet},
};

/*
 * Not in the app state, because the status bar shows it, too. An item of the status bar does
 * not belong to a page, so it cannot get the app state.
 */
static bool power;

static const char *status_text(void)
{
	return power ? reins_text(&lamp_status) : NULL;
}

REINS_STATUS_ITEM_DEFINE(lamp, 50, status_text);

bool lamp_is_on(void)
{
	return power;
}

void lamp_switch(bool on)
{
	power = on;
	LOG_INF("The lamp is %s", power ? "on" : "off");
	reins_status_bar_refresh();
}

void lamp_change_brightness(struct lamp *lamp, int step)
{
	lamp->brightness = CLAMP(lamp->brightness + step, BRIGHTNESS_MIN, BRIGHTNESS_MAX);
}

void lamp_set_color(struct lamp *lamp, size_t color)
{
	__ASSERT_NO_MSG(color < LAMP_COLORS);

	lamp->color = color;
	LOG_INF("Color %s", lamp_colors[color].id);
}

/* The rest of the state starts with zeros, so the color is the first one. */
static void lamp_init(void *state)
{
	struct lamp *lamp = state;

	lamp->brightness = BRIGHTNESS_MAX;
}

REINS_APP_DEFINE(lamp, &lamp_title, "main", struct lamp, .order = CONFIG_LAMP_ORDER,
		 .hidden = IS_ENABLED(CONFIG_LAMP_HIDDEN), .icon = &icon_lightbulb,
		 .init = lamp_init);
