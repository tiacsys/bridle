/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * What all pages of the lamp app share: its state, its rules, and texts that several files need.
 * This part of the app does not know LVGL.
 */

#ifndef LAMP_APP_H_
#define LAMP_APP_H_

#include <stdbool.h>
#include <stddef.h>

#include <bridle/reins/app.h>
#include <bridle/reins/text.h>

/** Number of colors */
#define LAMP_COLORS 6

/**
 * @brief App state, it survives page changes
 *
 * A page gets it with REINS_APP_STATE(). It reads the members, but only changes them with the
 * functions below.
 */
struct lamp {
	/** In percent */
	int brightness;
	/** Index in lamp_colors */
	size_t color;
};

REINS_APP_DECLARE(lamp, struct lamp);

struct lamp_color {
	const char *id;
	const struct reins_text *name;
};

extern const struct lamp_color lamp_colors[LAMP_COLORS];

REINS_TEXT_DECLARE(lamp_title);
REINS_TEXT_DECLARE(lamp_brightness);
REINS_TEXT_DECLARE(lamp_color);

/** @brief Make the lamp lighter, or darker with a negative step, within its limits */
void lamp_change_brightness(struct lamp *lamp, int step);

/** @brief Select one of lamp_colors */
void lamp_set_color(struct lamp *lamp, size_t color);

/** @brief Whether the lamp is on. This is not in the app state, see lamp_app.c. */
bool lamp_is_on(void);

/** @brief Switch the lamp on or off. The status bar shows it on every page. */
void lamp_switch(bool on);

#endif /* LAMP_APP_H_ */
