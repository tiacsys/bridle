/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One fixed language, with CONFIG_REINS_LANGUAGE_DEFAULT="de". The test defines German itself, as
 * a product does with a language that Kconfig does not know.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>

#include "common.h"
#include "reins_internal.h"

/**
 * @brief The image has one language, and the functions of the language say so
 *
 * An app that lists or selects languages compiles, and gets an error for all other languages.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_fixed_language, test_language)
{
	const struct reins_language *language = reins_language_get();

	zassert_str_equal(language->code, "de");
	zassert_str_equal(language->name, "Deutsch");
	zassert_equal_ptr(reins_language_next(NULL), language);
	zassert_is_null(reins_language_next(language));
	zassert_equal_ptr(reins_language_find("de"), language);
	zassert_is_null(reins_language_find("en"));
	zassert_is_null(reins_language_find("pt_BR"));
	zassert_is_null(reins_language_find(NULL));

	zassert_ok(reins_language_set("de"));
	zassert_equal(reins_language_set("en"), -ENOENT);
	zassert_equal(reins_language_set("pt_BR"), -ENOENT);
	zassert_equal(reins_language_set(NULL), -EINVAL);
	zassert_equal_ptr(reins_language_get(), language);
}

/**
 * @brief A text is in the fixed language, and in English without a translation
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_fixed_language, test_text)
{
	zassert_str_equal(reins_text(&hello_title), "Hallo");
	zassert_str_equal(reins_text(&hello_news), "%d neu von %s");
	zassert_str_equal(reins_text(&hello_untranslated), "Only English");

	zassert_str_equal(reins_translation_find(reins_language_get(), &hello_title), "Hallo");
	zassert_is_null(reins_translation_find(reins_language_get(), &hello_untranslated));
}

/**
 * @brief A text with a number is in the fixed language, and in English without a translation
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_fixed_language, test_plural)
{
	zassert_str_equal(reins_text_plural(&hello_minutes, 1), "Eine Minute");
	zassert_str_equal(reins_text_plural(&hello_minutes, 2), "%d Minuten");
	zassert_str_equal(reins_text_plural(&hello_days, 1), "%d Tag");
	zassert_str_equal(reins_text_plural(&hello_years, 1), "%d year");
	zassert_str_equal(reins_text_plural(&hello_years, 2), "%d years");
}

/**
 * @brief The image does not have the other languages of the app and their translations
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_fixed_language, test_only_this_language)
{
	int languages;
	int translations;
	int plurals;

	STRUCT_SECTION_COUNT(reins_language, &languages);
	STRUCT_SECTION_COUNT(reins_translation, &translations);
	STRUCT_SECTION_COUNT(reins_translation_plural, &plurals);

	zassert_equal(languages, 1, "%d languages", languages);
	zassert_equal(translations, 2, "%d translations", translations);
	zassert_equal(plurals, 2, "%d translations with a number", plurals);
}

/**
 * @brief Reins starts in the fixed language, and nothing tells about a change
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_fixed_language, test_start)
{
	sync_ui();

	zassert_ok(reins_registry_check());
	zassert_str_equal(language_in_open, "de");
	zassert_not_null(strstr(reins_dummy_status_bar(), "Hallo"), "%s", reins_dummy_status_bar());
	zassert_equal(language_updates, 0);
	zassert_equal(messages.count, 0);
}

ZTEST_SUITE(reins_fixed_language, NULL, NULL, NULL, NULL, NULL);
