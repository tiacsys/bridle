/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Texts of Reins that are visible to the user.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_TEXT_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_TEXT_H_

#include <stdbool.h>

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Visible texts with an English default
 * @defgroup reins_text Texts
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @cond INTERNAL_HIDDEN */

/* The artificial language joins strings, so an image without it has the same rule. */
#define _REINS_CHECK_LITERAL(_string)                                                              \
	BUILD_ASSERT(sizeof("" _string) > 0, "The text must be a string literal")

/*
 * The artificial language needs no translations by hand: each definition of a text also defines
 * its translation, from the same string.
 */
#ifdef CONFIG_REINS_LANGUAGE_PSEUDO
/*
 * Longer by at least 40 percent, short texts by more, as in many real translations. Only texts
 * with more than about 200 characters grow by less, because the last string is fixed. The compiler
 * keeps only one of the strings, and it is constant data. The size counts the zero at the end. The
 * spaces let a long text break into lines.
 */
#define _REINS_PSEUDO(_english)                                                                    \
	(sizeof(_english) <= 6    ? "[" _english "~~~~]"                                           \
	 : sizeof(_english) <= 11 ? "[" _english "~~~~~]"                                          \
	 : sizeof(_english) <= 16 ? "[" _english "~~~~ ~~]"                                        \
	 : sizeof(_english) <= 25 ? "[" _english "~~~~ ~~~~~]"                                     \
	 : sizeof(_english) <= 37 ? "[" _english "~~~~ ~~~~ ~~~~~]"                                \
	 : sizeof(_english) <= 55 ? "[" _english "~~~~ ~~~~ ~~~~ ~~~~ ~~]"                         \
	 : sizeof(_english) <= 81 ? "[" _english "~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~]"              \
	 : sizeof(_english) <= 121                                                                 \
		 ? "[" _english "~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~]"               \
		 : "[" _english "~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~"                \
		   " ~~~~ ~~~~ ~~~~ ~~~~ ~~~~ ~~~~~]")

#define _REINS_PSEUDO_TEXT(_id, _english)                                                          \
	REINS_TRANSLATION_DEFINE(qps_ploc, _id, _REINS_PSEUDO(_english))
#define _REINS_PSEUDO_TEXT_PLURAL(_id, _one, _other)                                               \
	REINS_TRANSLATION_PLURAL_DEFINE(qps_ploc, _id, .one = _REINS_PSEUDO(_one),                 \
					.other = _REINS_PSEUDO(_other))
#else
#define _REINS_PSEUDO_TEXT(_id, _english)            BUILD_ASSERT(true)
#define _REINS_PSEUDO_TEXT_PLURAL(_id, _one, _other) BUILD_ASSERT(true)
#endif

/** @endcond */

/** @brief A visible text. Define it with REINS_TEXT_DEFINE(). */
struct reins_text {
	/** Identifier, the same as the name of the variable */
	const char *id;
	/** English text */
	const char *english;
};

/**
 * @brief Define a visible text
 *
 * The identifier is a global symbol, so it has to be unique in the image. In C++, use this macro
 * outside of a namespace.
 *
 * @param _id      Identifier, and name of the variable
 * @param _english English text, a string literal
 * @param ...      Optional comment for translators, not part of the image
 */
#define REINS_TEXT_DEFINE(_id, _english, ...)                                                      \
	extern const Z_DECL_ALIGN(struct reins_text) _id;                                          \
	_REINS_CHECK_LITERAL(_english);                                                            \
	_REINS_PSEUDO_TEXT(_id, _english);                                                         \
	const STRUCT_SECTION_ITERABLE(reins_text, _id) = {                                         \
		.id = #_id,                                                                        \
		.english = _english,                                                               \
	}

/**
 * @brief Declare a text that is defined in another file
 *
 * @param _id Identifier of the text
 */
#define REINS_TEXT_DECLARE(_id) extern const Z_DECL_ALIGN(struct reins_text) _id

/**
 * @brief Get a text in the current language
 *
 * The current language is reins_language_get(). This is the translation of
 * REINS_TRANSLATION_DEFINE(), or the English text if there is none for this language.
 * If English is the fixed language, it is always the English text, see
 * @kconfig{CONFIG_REINS_LANGUAGE_FIXED}.
 *
 * Any thread can call this. It searches the translations of the image, one after the other.
 * The string is constant and stays valid, also after a change of the language.
 *
 * @param text Text, must not be NULL
 *
 * @return The text, never NULL
 */
const char *reins_text(const struct reins_text *text);

/**
 * @brief The forms that a text with a number can have
 *
 * These are the plural categories of the Unicode CLDR. English and German use "one" and "other".
 * No language needs more than these six, and every language has "other".
 */
enum reins_plural_form {
	/** For 0 in some languages, such as Arabic */
	REINS_PLURAL_ZERO,
	/** For 1, and in some languages also for other numbers, such as 21 */
	REINS_PLURAL_ONE,
	/** For 2 in some languages */
	REINS_PLURAL_TWO,
	/** For small numbers in some languages, such as 2 to 4 in Polish */
	REINS_PLURAL_FEW,
	/** For larger numbers in some languages */
	REINS_PLURAL_MANY,
	/** For all other numbers */
	REINS_PLURAL_OTHER,
};

/** @brief A visible text with a number. Define it with REINS_TEXT_PLURAL_DEFINE(). */
struct reins_text_plural {
	/** Identifier, the same as the name of the variable */
	const char *id;
	/** English text for 1 */
	const char *one;
	/** English text for all other numbers */
	const char *other;
	/** @cond INTERNAL_HIDDEN */
	/* Only a text leads to the check, so an image without such texts does not have its code. */
	int (*check)(const struct reins_text_plural *text);
	/** @endcond */
};

/** @cond INTERNAL_HIDDEN */

/* Log each wrong form of a text and of its translations, and return their number. */
int reins_text_plural_check(const struct reins_text_plural *text);

/** @endcond */

/**
 * @brief Define a visible text with a number, such as "1 minute" and "2 minutes"
 *
 * The identifier is a global symbol, so it has to be unique in the image. In C++, use this macro
 * outside of a namespace.
 *
 * Both texts are format strings for the same arguments. The text for 1 can leave out the last
 * conversions, for example "One minute left" and "%d minutes left". All other conversions have to
 * be the same, in the same order. Otherwise Reins stays off, see @ref reins_configuration_errors.
 *
 * @param _id    Identifier, and name of the variable
 * @param _one   English text for 1, a string literal
 * @param _other English text for all other numbers, a string literal
 * @param ...    Optional comment for translators, not part of the image
 */
#define REINS_TEXT_PLURAL_DEFINE(_id, _one, _other, ...)                                           \
	extern const Z_DECL_ALIGN(struct reins_text_plural) _id;                                   \
	_REINS_CHECK_LITERAL(_one);                                                                \
	_REINS_CHECK_LITERAL(_other);                                                              \
	_REINS_PSEUDO_TEXT_PLURAL(_id, _one, _other);                                              \
	const STRUCT_SECTION_ITERABLE(reins_text_plural, _id) = {                                  \
		.id = #_id,                                                                        \
		.one = _one,                                                                       \
		.other = _other,                                                                   \
		.check = reins_text_plural_check,                                                  \
	}

/**
 * @brief Declare a text with a number that is defined in another file
 *
 * @param _id Identifier of the text
 */
#define REINS_TEXT_PLURAL_DECLARE(_id) extern const Z_DECL_ALIGN(struct reins_text_plural) _id

/**
 * @brief Get the form of a text that fits a number, in the current language
 *
 * This only selects the format string. The caller formats it, with the number as an argument.
 *
 * The rule of the current language selects a form of REINS_TRANSLATION_PLURAL_DEFINE(). If the
 * translation does not have this form, it is "other". Without a translation, it is the English
 * text by the English rule. The sign of the number does not matter, so -1 has the form of 1.
 * Limit a value outside the range of `int` before the call, because the conversion to `int` can
 * change it into any other number.
 *
 * Any thread can call this. The string is constant and stays valid, also after a change of the
 * language.
 *
 * @param text   Text, must not be NULL
 * @param number The number
 *
 * @return The format string, never NULL
 */
const char *reins_text_plural(const struct reins_text_plural *text, int number);

/** @} */

#ifdef __cplusplus
}
#endif

#ifdef CONFIG_REINS_LANGUAGE_PSEUDO
/* For the macros above. At the end, because this file needs the types from here. */
#include <bridle/reins/language.h>
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_TEXT_H_ */
