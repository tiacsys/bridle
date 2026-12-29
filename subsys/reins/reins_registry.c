/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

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

#ifdef CONFIG_REINS_TRANSLATIONS

/*
 * Get the next conversion of a format string that takes an argument, as its types: "*" for
 * each width or precision from the arguments, the length and the conversion, such as "*ld".
 */
static bool next_conversion(const char **format, char type[8])
{
	const char *at = *format;

	while ((at = strchr(at, '%')) != NULL) {
		size_t length = 0;
		size_t size;

		at++;
		if (*at == '%') {
			at++;
			continue;
		}
		at += strspn(at, "-+ #0");
		if (*at == '*') {
			type[length++] = *at++;
		} else {
			at += strspn(at, "0123456789");
		}
		if (*at == '.') {
			at++;
			if (*at == '*') {
				type[length++] = *at++;
			} else {
				at += strspn(at, "0123456789");
			}
		}
		size = strspn(at, "hljztL");
		memcpy(&type[length], at, MIN(size, 2));
		length += MIN(size, 2);
		at += size;
		if (*at != '\0' && strchr("diouxXfFeEgGaAcspn", *at) != NULL) {
			type[length++] = *at;
			type[length] = '\0';
			*format = at + 1;
			return true;
		}
	}

	return false;
}

bool reins_formats_match(const char *english, const char *translation)
{
	while (true) {
		char expected[8];
		char found[8];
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

bool reins_format_fits(const char *other, const char *form)
{
	ARG_UNUSED(other);
	ARG_UNUSED(form);

	return false;
}

int reins_text_plural_check(const struct reins_text_plural *text)
{
	ARG_UNUSED(text);

	return 0;
}

const struct reins_translation_plural *
reins_translation_plural_find(const struct reins_language *language,
			      const struct reins_text_plural *text)
{
	ARG_UNUSED(language);
	ARG_UNUSED(text);

	return NULL;
}

const char *reins_text_plural(const struct reins_text_plural *text, int number)
{
	ARG_UNUSED(number);

	return text->other;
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
