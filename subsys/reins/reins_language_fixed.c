/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <bridle/reins/language.h>

/* Stubs, so that the tests compile */

static const struct reins_language english = {.code = "en", .name = "English"};

const struct reins_language *reins_language_next(const struct reins_language *prev)
{
	ARG_UNUSED(prev);

	return NULL;
}

const struct reins_language *reins_language_find(const char *code)
{
	ARG_UNUSED(code);

	return NULL;
}

const struct reins_language *reins_language_get(void)
{
	return &english;
}

int reins_language_set(const char *code)
{
	ARG_UNUSED(code);

	return -ENOSYS;
}

const char *reins_translation_find(const struct reins_language *language,
				   const struct reins_text *text)
{
	ARG_UNUSED(language);
	ARG_UNUSED(text);

	return NULL;
}
