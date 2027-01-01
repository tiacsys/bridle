/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The app and the languages of this test, and what both images share.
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

REINS_LANGUAGE_DEFINE(pt_BR, "Português");
REINS_LANGUAGE_DEFINE(de, "Deutsch");

struct messages messages;
char language_in_open[REINS_LANGUAGE_CODE_MAX + 1];

static int page_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	strcpy(language_in_open, reins_language_get()->code);

	return 0;
}

REINS_TEXT_DEFINE(hello_title, "Hello");
REINS_APP_DEFINE(hello, &hello_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(hello, main, &hello_title, struct reins_no_state, .open = page_open);
REINS_PAGE_DEFINE(hello, other, &hello_title, struct reins_no_state, .open = page_open);

static void language_changed(const struct zbus_channel *channel)
{
	const struct reins_language_msg *msg = zbus_chan_const_msg(channel);

	messages.count++;
	strcpy(messages.last, msg->code);
	strncpy(messages.thread, k_thread_name_get(k_current_get()), sizeof(messages.thread) - 1);
}

ZBUS_LISTENER_DEFINE(language_listener, language_changed);
ZBUS_CHAN_ADD_OBS(reins_language_chan, language_listener, 0);

void sync_ui(void)
{
	reins_dummy_sync();
}

/**
 * @brief The languages of the image, sorted by their code
 *
 * English is always there.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_languages, test_list)
{
	const struct reins_language *first = reins_language_next(NULL);
	const struct reins_language *second = reins_language_next(first);
	const struct reins_language *third = reins_language_next(second);

	zassert_str_equal(first->code, "de");
	zassert_str_equal(second->code, "en");
	zassert_str_equal(second->name, "English");
	zassert_str_equal(third->code, "pt_BR");
	zassert_is_null(reins_language_next(third));

	zassert_equal_ptr(reins_language_find("de"), first);
	zassert_is_null(reins_language_find("fr"));
	zassert_is_null(reins_language_find(NULL));
}

ZTEST_SUITE(reins_languages, NULL, NULL, NULL, NULL, NULL);
