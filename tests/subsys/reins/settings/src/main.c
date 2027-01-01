/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The app, the languages and the translations of this test, which all images share. So the same
 * code of an app builds with languages that change and with a fixed one.
 */

#include <string.h>

#include <zephyr/ztest.h>
#include <zephyr/zbus/zbus.h>

#include <bridle/reins/backends/dummy.h>

#include "common.h"

/**
 * @defgroup bridle_reins_settings_tests Reins Settings Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* In Portuguese, 0 has the same form as 1. */
static enum reins_plural_form portuguese(unsigned int number)
{
	return number <= 1 ? REINS_PLURAL_ONE : REINS_PLURAL_OTHER;
}

REINS_LANGUAGE_DEFINE(pt_BR, "Português", portuguese);
REINS_LANGUAGE_DEFINE(de, "Deutsch");

/*
 * Not a real language: it uses all six forms. Its form "one" is for 1, 21, 31 and so on, as in
 * some real languages, so it is easy to tell from the English rule.
 */
static enum reins_plural_form all_forms(unsigned int number)
{
	if (number % 10 == 1 && number != 11) {
		return REINS_PLURAL_ONE;
	}

	switch (number) {
	case 0:
		return REINS_PLURAL_ZERO;
	case 2:
		return REINS_PLURAL_TWO;
	case 3:
		return REINS_PLURAL_FEW;
	case 4:
		return REINS_PLURAL_MANY;
	case 99:
		/* A mistake of the rule */
		return (enum reins_plural_form)99;
	default:
		return REINS_PLURAL_OTHER;
	}
}

REINS_LANGUAGE_DEFINE(xx, "All forms", all_forms);

struct messages messages;
char language_in_open[REINS_LANGUAGE_CODE_MAX + 1];
char language_in_init[REINS_LANGUAGE_CODE_MAX + 1];
int language_updates;

static void app_init(void *state)
{
	ARG_UNUSED(state);

	strcpy(language_in_init, reins_language_get()->code);
}

static int page_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	strcpy(language_in_open, reins_language_get()->code);

	return 0;
}

/* The page also watches the language itself, as a page does that formats a text. */
static int page_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	ARG_UNUSED(ctx);

	if (reins_is_language_chan(channel)) {
		language_updates++;
	}

	return 0;
}

REINS_TEXT_DEFINE(hello_title, "Hello");
REINS_TEXT_DEFINE(hello_untranslated, "Only English");
REINS_TEXT_DEFINE(hello_news, "%d new from %s");

REINS_TRANSLATION_DEFINE(de, hello_title, "Hallo");
REINS_TRANSLATION_DEFINE(de, hello_news, "%d neu von %s");
REINS_TRANSLATION_DEFINE(pt_BR, hello_title, "Olá");

REINS_TEXT_PLURAL_DEFINE(hello_minutes, "One minute", "%d minutes");
REINS_TEXT_PLURAL_DEFINE(hello_days, "%d day", "%d days", "Time until the next service");
REINS_TEXT_PLURAL_DEFINE(hello_years, "%d year", "%d years");

REINS_TRANSLATION_PLURAL_DEFINE(de, hello_minutes, .one = "Eine Minute", .other = "%d Minuten");
REINS_TRANSLATION_PLURAL_DEFINE(de, hello_days, .one = "%d Tag", .other = "%d Tage");
REINS_TRANSLATION_PLURAL_DEFINE(pt_BR, hello_days, .one = "%d dia", .other = "%d dias");
REINS_TRANSLATION_PLURAL_DEFINE(xx, hello_minutes, .zero = "zero", .one = "one %d", .two = "two",
				.few = "few %d", .many = "many %d", .other = "other %d");
REINS_TRANSLATION_PLURAL_DEFINE(xx, hello_days, .one = "one %d", .other = "other %d");

REINS_APP_DEFINE(hello, &hello_title, "main", struct reins_no_state, .init = app_init);
REINS_PAGE_DEFINE(hello, main, &hello_title, struct reins_no_state, .open = page_open,
		  .update = page_update);
REINS_PAGE_WATCH_LANGUAGE(hello, main);
REINS_PAGE_DEFINE(hello, other, &hello_title, struct reins_no_state, .open = page_open);

static void language_changed(const struct zbus_channel *channel)
{
	const struct reins_language_msg *msg = zbus_chan_const_msg(channel);

	messages.count++;
	strcpy(messages.last, msg->code);
	strncpy(messages.thread, k_thread_name_get(k_current_get()), sizeof(messages.thread) - 1);
}

REINS_LANGUAGE_LISTENER_DEFINE(language_listener, language_changed);

void sync_ui(void)
{
	reins_dummy_sync();
}
