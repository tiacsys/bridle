/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One fixed language. The macros of language.h have dropped all others, so the image has the
 * language and its translations, or nothing at all with English. Nothing here changes, so any
 * thread can call these functions without a lock.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/sys/iterable_sections.h>

#include <bridle/reins/language.h>

/* Not in the list of languages, so that it needs no flash if nobody asks for the language. */
static const struct reins_language english = {.code = "en", .name = "English"};

const struct reins_language *reins_language_get(void)
{
	STRUCT_SECTION_FOREACH(reins_language, language) {
		return language;
	}

	/* Also if the language is missing. Then Reins stays off, but the firmware can still ask. */
	return &english;
}

const struct reins_language *reins_language_next(const struct reins_language *prev)
{
	return prev == NULL ? reins_language_get() : NULL;
}

const struct reins_language *reins_language_find(const char *code)
{
	const struct reins_language *language = reins_language_get();

	return code != NULL && strcmp(language->code, code) == 0 ? language : NULL;
}

int reins_language_set(const char *code)
{
	if (code == NULL) {
		return -EINVAL;
	}

	return reins_language_find(code) != NULL ? 0 : -ENOENT;
}
