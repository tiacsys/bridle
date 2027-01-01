/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The artificial language as the fixed one, with CONFIG_REINS_LANGUAGE_DEFAULT="qps_ploc" only */

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/ztest.h>

#include "common.h"
#include "reins_internal.h"

/**
 * @brief The artificial language can be the only one of the image
 *
 * The image has no other language, also not those that the app defines.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_fixed_artificial, test_texts)
{
	int languages;

	STRUCT_SECTION_COUNT(reins_language, &languages);

	zassert_ok(reins_registry_check());
	zassert_equal(languages, 1, "%d languages", languages);
	zassert_str_equal(reins_language_get()->code, "qps_ploc");
	zassert_str_equal(reins_text(&hello_title), "[Hello~~~~]");
	zassert_str_equal(reins_text_plural(&hello_minutes, 1), "[One minute~~~~~]");
	zassert_str_equal(reins_text_plural(&hello_minutes, 2), "[%d minutes~~~~~]");
}

ZTEST_SUITE(reins_fixed_artificial, NULL, NULL, NULL, NULL, NULL);
