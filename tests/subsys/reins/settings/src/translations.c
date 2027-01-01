/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Languages and translations, and what happens when the language changes while a page is visible */

#include <limits.h>
#include <string.h>

#include <zephyr/sys/iterable_sections.h>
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
	const struct reins_language *fourth = reins_language_next(third);
	const struct reins_language *fifth = reins_language_next(fourth);

	zassert_str_equal(first->code, "de");
	zassert_str_equal(second->code, "en");
	zassert_str_equal(second->name, "English");
	zassert_str_equal(third->code, "pt_BR");
	zassert_str_equal(fourth->code, "qps_ploc");
	zassert_str_equal(fifth->code, "xx");
	zassert_is_null(reins_language_next(fifth));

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
 * @brief A text with a number has the form that the current language uses for this number
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_plural)
{
	zassert_str_equal(reins_text_plural(&hello_minutes, 1), "One minute");
	zassert_str_equal(reins_text_plural(&hello_minutes, -1), "One minute");
	zassert_str_equal(reins_text_plural(&hello_minutes, 0), "%d minutes");
	zassert_str_equal(reins_text_plural(&hello_minutes, 2), "%d minutes");
	zassert_str_equal(reins_text_plural(&hello_minutes, 21), "%d minutes");
	zassert_str_equal(reins_text_plural(&hello_minutes, INT_MIN), "%d minutes");

	set_language("de");
	zassert_str_equal(reins_text_plural(&hello_minutes, 1), "Eine Minute");
	zassert_str_equal(reins_text_plural(&hello_minutes, 0), "%d Minuten");
	zassert_str_equal(reins_text_plural(&hello_minutes, 21), "%d Minuten");

	set_language("pt_BR");
	zassert_str_equal(reins_text_plural(&hello_days, 0), "%d dia");
	zassert_str_equal(reins_text_plural(&hello_days, 1), "%d dia");
	zassert_str_equal(reins_text_plural(&hello_days, 2), "%d dias");

	set_language("xx");
	zassert_str_equal(reins_text_plural(&hello_minutes, 0), "zero");
	zassert_str_equal(reins_text_plural(&hello_minutes, 21), "one %d");
	zassert_str_equal(reins_text_plural(&hello_minutes, -21), "one %d");
	zassert_str_equal(reins_text_plural(&hello_minutes, 2), "two");
	zassert_str_equal(reins_text_plural(&hello_minutes, 3), "few %d");
	zassert_str_equal(reins_text_plural(&hello_minutes, 4), "many %d");
	zassert_str_equal(reins_text_plural(&hello_minutes, 5), "other %d");
	zassert_str_equal(reins_text_plural(&hello_minutes, 99), "other %d", "Wrong rule");
}

/**
 * @brief A missing form is "other", and a missing translation is English by the English rule
 *
 * In the test language, 21 has the form "one", which would be wrong for the English text.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_plural_missing)
{
	const struct reins_language *xx = reins_language_find("xx");

	set_language("xx");
	zassert_str_equal(reins_text_plural(&hello_days, 1), "one %d");
	zassert_str_equal(reins_text_plural(&hello_days, 0), "other %d");
	zassert_str_equal(reins_text_plural(&hello_days, 3), "other %d");
	zassert_str_equal(reins_text_plural(&hello_years, 1), "%d year");
	zassert_str_equal(reins_text_plural(&hello_years, 21), "%d years");

	zassert_str_equal(reins_translation_plural_find(xx, &hello_days)->forms.other, "other %d");
	zassert_is_null(reins_translation_plural_find(xx, &hello_years));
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
		{"100 %", "[100 %~~~~]", true},
		{"%d min left", "Noch %s min", false},
		{"%d min left", "Noch min", false},
		{"Time left", "Noch %d min", false},
		{"%d of %s", "%s: %d", false},
		{"%d", "%ld", false},
		{"%lld", "%ld", false},
		{"%s", "%.*s", false},
		{"%d", "%d %s", false},
		/* A width reads one argument more, and a precision limits the string. */
		{"%*s", "%.*s", false},
		{"%.5s", "%s", false},
		{"%.5s of %5d", "%8.5s von %3d", true},
		/* Some C libraries read an argument here, others do not. */
		{"Minutes", "%1$s", false},
		{"%1$s of %2$d", "%1$s von %2$d", true},
		{"%1$s of %2$d", "%2$s von %1$d", false},
		{"%d m", "%d %k", false},
		{"100 % of all", "100 %, alle", false},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		zassert_equal(reins_formats_match(c->english, c->translation), c->match,
			      "\"%s\" and \"%s\"", c->english, c->translation);
	}
}

/**
 * @brief The artificial language shows each text longer and in brackets
 *
 * The conversions of a format string stay as they are.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_artificial)
{
	set_language("qps_ploc");

	zassert_str_equal(reins_text(&hello_title), "[Hello~~~~]");
	zassert_str_equal(reins_text(&hello_news), "[%d new from %s~~~~ ~~]");
	zassert_str_equal(reins_text_plural(&hello_minutes, 1), "[One minute~~~~~]");
	zassert_str_equal(reins_text_plural(&hello_minutes, 2), "[%d minutes~~~~~]");
}

static void check_artificial(const char *id, const char *english, const char *string)
{
	size_t size = strlen(english);
	size_t length;

	zassert_not_null(string, "%s is missing", id);
	length = strlen(string);
	zassert_true(length * 10 >= size * 14, "%s is too short: %s", id, string);
	zassert_equal(string[0], '[', "%s", string);
	zassert_mem_equal(&string[1], english, size, "%s", string);
	zassert_equal(string[length - 1], ']', "%s", string);
}

/**
 * @brief Each text of the image is in the artificial language, also a text of an app
 *
 * Nobody writes these translations, so a text without one is a mistake in Reins. Each of them is
 * the English text in brackets, longer by at least 40 percent.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_artificial_all)
{
	const struct reins_language *language = reins_language_find("qps_ploc");

	STRUCT_SECTION_FOREACH(reins_text, text) {
		check_artificial(text->id, text->english, reins_translation_find(language, text));
	}
	STRUCT_SECTION_FOREACH(reins_text_plural, text) {
		const struct reins_translation_plural *translation =
			reins_translation_plural_find(language, text);

		zassert_not_null(translation, "%s is missing", text->id);
		check_artificial(text->id, text->one, translation->forms.one);
		check_artificial(text->id, text->other, translation->forms.other);
	}
}

/**
 * @brief A form of a text with a number can leave out the last arguments, but no others
 *
 * printf() ignores arguments that are left. If a form leaves out the first one of two, the second
 * conversion gets a wrong argument.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_translations, test_plural_formats)
{
	static const struct {
		const char *other;
		const char *form;
		bool fits;
	} cases[] = {
		{"%d minutes", "%d minute", true},
		{"%d minutes", "One minute", true},
		{"%s: %d minutes", "%s: one minute", true},
		{"%d minutes", "One minute, 100 %%", true},
		{"%d minutes of %s", "One minute of %s", false},
		{"%d minutes", "%s minute", false},
		{"%d minutes", "%ld minute", false},
		{"%d minutes", "%d minute of %d", false},
		{"Minutes", "%d minute", false},
		/* Some C libraries take an argument here, others do not. */
		{"%d minutes", "%1$s minute", false},
		{"%d minutes", "%d minute %1$s", false},
		{"%d of %d", "%1$s %d", false},
		{"Minutes", "%1$s", false},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		zassert_equal(reins_format_fits(c->other, c->form), c->fits, "\"%s\" and \"%s\"",
			      c->other, c->form);
	}
}

ZTEST_SUITE(reins_translations, NULL, NULL, before, after, NULL);
