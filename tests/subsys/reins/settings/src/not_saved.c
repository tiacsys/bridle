/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The language without a storage, with CONFIG_REINS_LANGUAGE_DEFAULT="de".
 */

#include <string.h>

#include <zephyr/settings/settings.h>
#include <zephyr/ztest.h>

#include "common.h"

/**
 * @brief Without a storage, a change applies and is announced, and lasts until the restart
 *
 * At the start, the default language of Kconfig applies, and a load changes nothing.
 * The settings subsystem can still set the value while the device runs.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_not_saved, test_no_storage)
{
	const struct reins_language_msg *msg = zbus_chan_const_msg(&reins_language_chan);

	sync_ui();
	zassert_str_equal(language_in_open, "de");
	zassert_str_equal(msg->code, "de");
	zassert_equal(messages.count, 0);

	zassert_ok(reins_language_set("en"));
	sync_ui();
	zassert_str_equal(messages.last, "en");
	zassert_ok(settings_load());
	zassert_str_equal(reins_language_get()->code, "en");

	zassert_ok(settings_runtime_set("reins/language", "pt_BR", 5));
	sync_ui();
	zassert_str_equal(reins_language_get()->code, "pt_BR");
	zassert_str_equal(messages.last, "pt_BR");
	zassert_equal(messages.count, 2);
}

ZTEST_SUITE(reins_not_saved, NULL, NULL, NULL, NULL, NULL);
