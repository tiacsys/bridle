/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_REINS_SETTINGS_COMMON_H_
#define BRIDLE_TESTS_SUBSYS_REINS_SETTINGS_COMMON_H_

#include <zephyr/kernel.h>

#include <bridle/reins/reins.h>

/* What the listener of the channel has seen */
struct messages {
	int count;
	char last[REINS_LANGUAGE_CODE_MAX + 1];
	/* Name of the thread that has published the last one */
	char thread[CONFIG_THREAD_MAX_NAME_LEN];
};

extern struct messages messages;

/* The language that the home page has seen when it opened */
extern char language_in_open[REINS_LANGUAGE_CODE_MAX + 1];

/* The language that the init callback of the app has seen */
extern char language_in_init[REINS_LANGUAGE_CODE_MAX + 1];

/* How often the home page was told about the language */
extern int language_updates;

REINS_TEXT_DECLARE(hello_title);
REINS_TEXT_DECLARE(hello_untranslated);
REINS_TEXT_DECLARE(hello_news);
REINS_TEXT_PLURAL_DECLARE(hello_minutes);
REINS_TEXT_PLURAL_DECLARE(hello_days);
REINS_TEXT_PLURAL_DECLARE(hello_years);

/* Wait until Reins has published what there is to publish */
void sync_ui(void);

#endif /* BRIDLE_TESTS_SUBSYS_REINS_SETTINGS_COMMON_H_ */
