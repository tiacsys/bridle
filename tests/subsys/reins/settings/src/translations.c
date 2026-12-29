/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Languages and translations, and what happens when the language changes while a page is visible */

#include <string.h>

#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>

#include "common.h"
#include "reins_internal.h"
#include "test_backend.h"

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

/* Changes of the display before the test */
static int changes_before;

static int changes(void)
{
	return test_backend_language_changes() - changes_before;
}

static void set_language(const char *code)
{
	zassert_ok(reins_language_set(code));
	sync_ui();
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	test_backend_transitions(false);
	test_backend_end_transition();
	zassert_ok(reins_open("hello/main", NULL, 0));
	set_language("en");
	trace_clear();
	messages.count = 0;
	changes_before = test_backend_language_changes();
}

static void after(void *fixture)
{
	before(fixture);
}

/**
 * @brief A text is in the current language, and in English without a translation
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_text)
{
	const struct reins_language *de = reins_language_find("de");

	zassert_str_equal(reins_text(&hello_title), "Hello");
	set_language("de");
	zassert_str_equal(reins_text(&hello_title), "Hallo");
	zassert_str_equal(reins_text(&hello_untranslated), "Only English");
	set_language("pt_BR");
	zassert_str_equal(reins_text(&hello_title), "Olá");
	zassert_str_equal(reins_text(&hello_news), "%d new from %s");

	zassert_str_equal(reins_translation_find(de, &hello_title), "Hallo");
	zassert_is_null(reins_translation_find(de, &hello_untranslated));
}

/**
 * @brief A change shows the new texts on the visible page and in the status bar
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_change)
{
	zassert_not_null(strstr(reins_dummy_status_bar(), "Hello"), "%s", reins_dummy_status_bar());

	language_updates = 0;
	set_language("de");

	zassert_equal(changes(), 1);
	zassert_equal(language_updates, 1);
	/* The page stays as it is. */
	zassert_str_equal(trace_get(), "");
	zassert_not_null(strstr(reins_dummy_status_bar(), "Hallo"), "%s", reins_dummy_status_bar());
	zassert_str_equal(test_backend_visible(), "hello/main");
	zassert_equal(messages.count, 1);
}

/**
 * @brief Several fast changes end in one change on the display, to the last language
 *
 * The test holds the lock of the toolkit, so the UI thread cannot keep up.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_fast_changes)
{
	int results = 0;
	int shown;

	reins_backend.lock();
	results |= reins_language_set("de");
	results |= reins_language_set("en");
	results |= reins_language_set("pt_BR");
	k_msleep(10);
	shown = changes();
	reins_backend.unlock();
	sync_ui();

	zassert_ok(results);
	zassert_equal(shown, 0, "Changed without the lock of the toolkit");
	zassert_equal(changes(), 1, "%d changes", changes());
	zassert_not_null(strstr(reins_dummy_status_bar(), "Olá"), "%s", reins_dummy_status_bar());
	zassert_equal(messages.count, 1);
	zassert_str_equal(messages.last, "pt_BR");
}

/**
 * @brief The texts do not change during a page transition, but after it
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_change_during_transition)
{
	test_backend_transitions(true);
	zassert_ok(reins_open("hello/other", NULL, 0));
	sync_ui();
	trace_clear();

	set_language("de");
	zassert_equal(changes(), 0);
	zassert_equal(messages.count, 0);

	test_backend_end_transition();
	sync_ui();
	zassert_equal(changes(), 1);
	zassert_equal(messages.count, 1);
}

/**
 * @brief A translation of a format string has to take the same arguments
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_formats)
{
	static const struct {
		const char *english;
		const char *translation;
		bool match;
	} cases[] = {
		{"Back", "Zurück", true},
		{"%d min left", "Noch %d min", true},
		{"%5.1f of %s", "%.3f von %s", true},
		{"100 %%", "100 %%", true},
		{"%d%%", "%d %%", true},
		{"100 %", "100 %", true},
		{"%d min left", "Noch %s min", false},
		{"%d min left", "Noch min", false},
		{"Time left", "Noch %d min", false},
		{"%d of %s", "%s: %d", false},
		{"%d", "%ld", false},
		{"%lld", "%ld", false},
		{"%s", "%.*s", false},
		{"%d", "%d %s", false},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		zassert_equal(reins_formats_match(c->english, c->translation), c->match,
			      "\"%s\" and \"%s\"", c->english, c->translation);
	}
}

ZTEST_SUITE(reins_translations, NULL, NULL, before, after, NULL);
