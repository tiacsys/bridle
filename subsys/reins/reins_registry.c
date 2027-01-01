/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <ctype.h>
#include <string.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/iterable_sections.h>

#include <bridle/reins/language.h>
#include <bridle/reins/reins.h>

#include "reins_internal.h"
#include "reins_page_names.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

/* The actions of Reins itself, REINS_ACTION_DEFINE() is only for products. */
#define BUILT_IN_ACTION(_name, _code)                                                              \
	const STRUCT_SECTION_ITERABLE(reins_action, _reins_action_##_name) = {                     \
		.name = #_name,                                                                    \
		.code = _code,                                                                     \
	}

BUILT_IN_ACTION(previous, REINS_ACTION_PREVIOUS);
BUILT_IN_ACTION(next, REINS_ACTION_NEXT);
BUILT_IN_ACTION(up, REINS_ACTION_UP);
BUILT_IN_ACTION(down, REINS_ACTION_DOWN);
BUILT_IN_ACTION(left, REINS_ACTION_LEFT);
BUILT_IN_ACTION(right, REINS_ACTION_RIGHT);
BUILT_IN_ACTION(select, REINS_ACTION_SELECT);
BUILT_IN_ACTION(back, REINS_ACTION_BACK);
BUILT_IN_ACTION(home, REINS_ACTION_HOME);

/* Order of two entries in a list. Names are unique, so 0 means the same entry. */
static int compare(uint16_t order_a, const char *name_a, uint16_t order_b, const char *name_b)
{
	if (order_a != order_b) {
		return order_a < order_b ? -1 : 1;
	}

	return strcmp(name_a, name_b);
}

const struct reins_app *reins_app_next(const struct reins_app *prev)
{
	const struct reins_app *next = NULL;

	STRUCT_SECTION_FOREACH(reins_app, app) {
		if (prev != NULL && compare(app->order, app->name, prev->order, prev->name) <= 0) {
			continue;
		}
		if (next == NULL || compare(app->order, app->name, next->order, next->name) < 0) {
			next = app;
		}
	}

	return next;
}

const struct reins_page *reins_page_next(const struct reins_app *app, const struct reins_page *prev)
{
	const struct reins_page *next = NULL;

	STRUCT_SECTION_FOREACH(reins_page, page) {
		if (page->app != app) {
			continue;
		}
		if (prev != NULL &&
		    compare(page->order, page->name, prev->order, prev->name) <= 0) {
			continue;
		}
		if (next == NULL || compare(page->order, page->name, next->order, next->name) < 0) {
			next = page;
		}
	}

	return next;
}

static const struct reins_page *find_in_app(const struct reins_app *app, const char *name)
{
	STRUCT_SECTION_FOREACH(reins_page, page) {
		if (page->app == app && strcmp(page->name, name) == 0) {
			return page;
		}
	}

	return NULL;
}

const struct reins_page *reins_page_find(const char *name)
{
	const char *slash;
	size_t app_len;

	if (name == NULL) {
		return NULL;
	}

	slash = strchr(name, '/');
	app_len = slash != NULL ? (size_t)(slash - name) : strlen(name);

	STRUCT_SECTION_FOREACH(reins_app, app) {
		if (strlen(app->name) == app_len && memcmp(app->name, name, app_len) == 0) {
			return find_in_app(app, slash != NULL ? slash + 1 : app->default_page);
		}
	}

	return NULL;
}

/* Room for the longest type, such as "12$*.*lld" */
#define TYPE_SIZE 16

static size_t append(char type[TYPE_SIZE], size_t length, const char *from, size_t count)
{
	count = MIN(count, TYPE_SIZE - 1 - length);
	memcpy(&type[length], from, count);
	type[length + count] = '\0';

	return length + count;
}

/*
 * Get the next conversion of a format string, but not "%%", as its type: all parts that say which
 * arguments it reads. These are the position ("1$"), a width or precision from the arguments ("*",
 * ".*"), the length and the conversion ("ld"). For a string, a fixed precision is a part as well,
 * because the string can have no end without it.
 *
 * Anything else after "%" has the type "?", with the character that is not known here. Some C
 * libraries read an argument for it, so it has to be the same in both strings.
 */
static bool next_conversion(const char **format, char type[TYPE_SIZE])
{
	static const char digits[] = "0123456789";
	const char *at = *format;
	const char *precision;
	size_t length = 0;
	size_t size;

	while ((at = strchr(at, '%')) != NULL && at[1] == '%') {
		at += 2;
	}
	if (at == NULL) {
		return false;
	}
	at++;

	size = strspn(at, digits);
	if (at[size] == '$') {
		length = append(type, length, at, size + 1);
		at += size + 1;
	}
	at += strspn(at, "-+ #0");
	if (*at == '*') {
		length = append(type, length, at++, 1);
	} else {
		at += strspn(at, digits);
	}
	precision = at;
	if (*at == '.') {
		at++;
		at += *at == '*' ? 1 : strspn(at, digits);
	}
	size = strspn(at, "hljztL");
	if (at[size] == 's' || (at > precision && at[-1] == '*')) {
		length = append(type, length, precision, at - precision);
	}

	if (at[size] != '\0' && strchr("diouxXfFeEgGaAcspn", at[size]) != NULL) {
		append(type, length, at, size + 1);
		*format = at + size + 1;
		return true;
	}

	at += size;
	length = append(type, 0, "?", 1);
	/* No library knows a space or a punctuation mark, such as in "100 %, done". */
	if (isalpha((unsigned char)*at) != 0 || *at == '%' || *at == '\'') {
		append(type, length, at, 1);
	}
	*format = at;

	return true;
}

bool reins_formats_match(const char *english, const char *translation)
{
	while (true) {
		char expected[TYPE_SIZE];
		char found[TYPE_SIZE];
		bool more = next_conversion(&english, expected);

		if (next_conversion(&translation, found) != more) {
			return false;
		}
		if (!more) {
			return true;
		}
		if (strcmp(expected, found) != 0) {
			return false;
		}
	}
}

bool reins_format_fits(const char *other, const char *form)
{
	char expected[TYPE_SIZE];
	char found[TYPE_SIZE];

	while (next_conversion(&form, found)) {
		if (!next_conversion(&other, expected) || strcmp(expected, found) != 0) {
			return false;
		}
	}

	return true;
}

static int check_form(const struct reins_text_plural *text, const char *language, const char *name,
		      const char *form)
{
	if (form == NULL || reins_format_fits(text->other, form)) {
		return 0;
	}

	LOG_ERR("The form \"%s\" of %s in %s has other format conversions than the English text",
		name, text->id, language);

	return 1;
}

int reins_text_plural_check(const struct reins_text_plural *text)
{
	int errors;

	if (text->other == NULL) {
		LOG_ERR("Text %s has no form \"other\"", text->id);
		return 1;
	}

	errors = check_form(text, "en", "one", text->one);

	STRUCT_SECTION_FOREACH(reins_translation_plural, translation) {
		const struct reins_plural_forms *forms = &translation->forms;
		const char *language = translation->language->code;

		if (translation->text != text) {
			continue;
		}

		errors += check_form(text, language, "zero", forms->zero);
		errors += check_form(text, language, "one", forms->one);
		errors += check_form(text, language, "two", forms->two);
		errors += check_form(text, language, "few", forms->few);
		errors += check_form(text, language, "many", forms->many);

		/* It is for most numbers and for each missing form, so it needs all arguments. */
		if (forms->other == NULL || !reins_formats_match(text->other, forms->other)) {
			LOG_ERR("The form \"other\" of %s in %s is missing, or has other format "
				"conversions than the English text",
				text->id, language);
			errors++;
		}
	}

	return errors;
}

#ifdef CONFIG_REINS_TRANSLATIONS

/* A wrong conversion in a translation would crash the firmware when the text is formatted. */
static int check_translations(void)
{
	int errors = 0;

	STRUCT_SECTION_FOREACH(reins_translation, translation) {
		if (translation->string == NULL ||
		    !reins_formats_match(translation->text->english, translation->string)) {
			LOG_ERR("The translation of %s into %s has other format conversions than "
				"the English text",
				translation->text->id, translation->language->code);
			errors++;
		}
	}

	return errors;
}

#endif /* CONFIG_REINS_TRANSLATIONS */

const char *reins_translation_find(const struct reins_language *language,
				   const struct reins_text *text)
{
	STRUCT_SECTION_FOREACH(reins_translation, translation) {
		if (translation->text == text && translation->language == language) {
			return translation->string;
		}
	}

	return NULL;
}

const char *reins_text(const struct reins_text *text)
{
#ifdef CONFIG_REINS_TRANSLATIONS
	const char *string = reins_translation_find(reins_language_get(), text);

	if (string != NULL) {
		return string;
	}
#endif

	return text->english;
}

const struct reins_translation_plural *
reins_translation_plural_find(const struct reins_language *language,
			      const struct reins_text_plural *text)
{
	STRUCT_SECTION_FOREACH(reins_translation_plural, translation) {
		if (translation->text == text && translation->language == language) {
			return translation;
		}
	}

	return NULL;
}

/* The rule of English and German, and of each language without a rule of its own */
static enum reins_plural_form one_or_other(unsigned int number)
{
	return number == 1 ? REINS_PLURAL_ONE : REINS_PLURAL_OTHER;
}

static const char *get_form(const struct reins_plural_forms *forms, enum reins_plural_form form)
{
	const char *string;

	switch (form) {
	case REINS_PLURAL_ZERO:
		string = forms->zero;
		break;
	case REINS_PLURAL_ONE:
		string = forms->one;
		break;
	case REINS_PLURAL_TWO:
		string = forms->two;
		break;
	case REINS_PLURAL_FEW:
		string = forms->few;
		break;
	case REINS_PLURAL_MANY:
		string = forms->many;
		break;
	default:
		string = forms->other;
		break;
	}

	return string != NULL ? string : forms->other;
}

const char *reins_text_plural(const struct reins_text_plural *text, int number)
{
	/* Not abs(), because INT_MIN has no positive counterpart. */
	unsigned int absolute = number < 0 ? 0U - (unsigned int)number : (unsigned int)number;
	const struct reins_plural_forms english = {.one = text->one, .other = text->other};

#ifdef CONFIG_REINS_TRANSLATIONS
	const struct reins_language *language = reins_language_get();
	const struct reins_translation_plural *translation =
		reins_translation_plural_find(language, text);

	if (translation != NULL) {
		reins_plural_rule_t rule =
			language->plural != NULL ? language->plural : one_or_other;
		const char *string = get_form(&translation->forms, rule(absolute));

		if (string != NULL) {
			return string;
		}
	}
#endif

	/* The rule of the current language does not fit the English text. */
	return get_form(&english, one_or_other(absolute));
}

const char *reins_action_name(reins_action_t code)
{
	STRUCT_SECTION_FOREACH(reins_action, action) {
		if (action->code == code) {
			return action->name;
		}
	}

	return NULL;
}

static int check_actions(void)
{
	int errors = 0;

	STRUCT_SECTION_FOREACH(reins_action, action) {
		/* The first one with this code */
		const char *name = reins_action_name(action->code);

		if (name != action->name) {
			LOG_ERR("Actions %s and %s have the same code 0x%04x", name, action->name,
				action->code);
			errors++;
		}
	}

	return errors;
}

#ifdef REINS_PAGE_NAMES

/* The version of a page can come from the product, and it is easy to forget. */
static int check_page_names(void)
{
	static const char *const names[] = {REINS_PAGE_NAMES};
	int errors = 0;

	ARRAY_FOR_EACH(names, i) {
		if (reins_page_find(names[i]) == NULL) {
			LOG_ERR("Page %s does not exist, but its app needs it", names[i]);
			errors++;
		}
	}

	return errors;
}

#endif /* REINS_PAGE_NAMES */

int reins_registry_check(void)
{
	int errors = check_actions();

	STRUCT_SECTION_FOREACH(reins_page, page) {
		if (page->open == NULL) {
			LOG_ERR("Page %s/%s has no open callback", page->app->name, page->name);
			errors++;
		}
		if (page->title == NULL) {
			LOG_ERR("Page %s/%s has no title", page->app->name, page->name);
			errors++;
		}
	}

#ifdef CONFIG_REINS_WATCH
	STRUCT_SECTION_FOREACH(reins_page_watch, watch) {
		if (watch->page->update == NULL) {
			LOG_ERR("Page %s/%s watches a channel, but has no update callback",
				watch->page->app->name, watch->page->name);
			errors++;
		}
	}
#endif

	STRUCT_SECTION_FOREACH(reins_app, app) {
		if (app->title == NULL) {
			LOG_ERR("App %s has no title", app->name);
			errors++;
		}
		if (find_in_app(app, app->default_page) == NULL) {
			LOG_ERR("Default page %s/%s does not exist", app->name, app->default_page);
			errors++;
		}
	}

	STRUCT_SECTION_FOREACH(reins_text_plural, text) {
		errors += text->check(text);
	}

#ifdef CONFIG_REINS_TRANSLATIONS
	errors += check_translations();
	if (reins_language_find(CONFIG_REINS_LANGUAGE_DEFAULT) == NULL) {
		LOG_ERR("Default language %s does not exist", CONFIG_REINS_LANGUAGE_DEFAULT);
		errors++;
	}
#endif

#ifdef REINS_PAGE_NAMES
	errors += check_page_names();
#endif

	if (CONFIG_REINS_HOME[0] == '\0') {
		LOG_ERR("CONFIG_REINS_HOME is not set");
		errors++;
	} else if (reins_page_find(CONFIG_REINS_HOME) == NULL) {
		LOG_ERR("Home page %s does not exist", CONFIG_REINS_HOME);
		errors++;
	}

	return errors;
}
