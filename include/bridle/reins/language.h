/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief The language of Reins, and the languages that an image has.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_LANGUAGE_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_LANGUAGE_H_

#include <stdbool.h>

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>
#include <zephyr/zbus/zbus.h>

#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Current language and the languages of the image
 * @defgroup reins_language Language
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 *
 * An image has either one fixed language, with @kconfig{CONFIG_REINS_LANGUAGE_FIXED}, or languages
 * that change at run time, with @kconfig{CONFIG_REINS_LANGUAGE_SWITCHABLE}. The same code of an app
 * compiles in both cases, if it follows the language with REINS_PAGE_WATCH_LANGUAGE() and
 * REINS_LANGUAGE_LISTENER_DEFINE().
 *
 * @{
 */

/** @brief Largest length of a language code, without the terminating zero */
#define REINS_LANGUAGE_CODE_MAX 15

/**
 * @brief Select the form of a text with a number
 *
 * Any thread can call this function, so it only uses its parameter.
 *
 * @param number The number without its sign
 *
 * @return The form that the language uses for this number
 */
typedef enum reins_plural_form (*reins_plural_rule_t)(unsigned int number);

/** @brief A language of the image. Define it with REINS_LANGUAGE_DEFINE(). */
struct reins_language {
	/** Code, such as "de" or "pt_BR" */
	const char *code;
	/** Name of the language in this language, such as "Deutsch" */
	const char *name;
	/** Rule for texts with a number, or NULL for the rule of English and German */
	reins_plural_rule_t plural;
};

/** @cond INTERNAL_HIDDEN */

/*
 * Keep a definition only if the image has its language. CMake defines the name
 * REINS_LANGUAGE_FIXED_<code> as 1 for the fixed language.
 */
#ifdef CONFIG_REINS_LANGUAGE_FIXED
#define _REINS_IF_LANGUAGE(_code, _definition)                                                     \
	COND_CODE_1(REINS_LANGUAGE_FIXED_##_code, _definition, (BUILD_ASSERT(true)))
#else
#define _REINS_IF_LANGUAGE(_code, _definition) __DEBRACKET _definition
#endif

/* The optional rule of a language */
#define _REINS_PLURAL_RULE(...) COND_CODE_1(IS_EMPTY(__VA_ARGS__), (NULL), (__VA_ARGS__))

/** @endcond */

/**
 * @brief Add a language to the image
 *
 * Each code can only be defined once. With languages that change, English is always there, with
 * the code "en". With a fixed language, the definitions of all other languages are dropped.
 *
 * @param _code Code of the language, such as `de` or `pt_BR`, without quotes
 * @param _name Name of the language in this language, in UTF-8
 * @param ...   Optional rule for texts with a number, a function of the type reins_plural_rule_t.
 *              Without it, 1 has the form "one" and all other numbers have the form "other", as
 *              in English and German.
 */
#define REINS_LANGUAGE_DEFINE(_code, _name, ...)                                                   \
	BUILD_ASSERT(sizeof(#_code) <= REINS_LANGUAGE_CODE_MAX + 1, "Language code is too long");  \
	/* Uses the rule, so that the compiler does not warn if the language is dropped. */        \
	static const reins_plural_rule_t _reins_plural_rule_##_code __maybe_unused =               \
		_REINS_PLURAL_RULE(__VA_ARGS__);                                                   \
	_REINS_IF_LANGUAGE(                                                                        \
		_code, (/* C++ makes a constant local to its file without this. */                 \
			extern const Z_DECL_ALIGN(struct reins_language) _reins_language_##_code;  \
			const STRUCT_SECTION_ITERABLE(reins_language, _reins_language_##_code) = { \
				.code = #_code,                                                    \
				.name = _name,                                                     \
				.plural = _REINS_PLURAL_RULE(__VA_ARGS__),                         \
			}))

/** @brief A text in another language. Define it with REINS_TRANSLATION_DEFINE(). */
struct reins_translation {
	/** Language of the string */
	const struct reins_language *language;
	/** The text that it translates */
	const struct reins_text *text;
	/** The translation, in UTF-8 */
	const char *string;
};

/**
 * @brief Translate a text
 *
 * The translation is constant data, and needs no RAM. It can be in any C file of the image, so
 * a product translates its own texts, and also those of Reins. A text without a translation
 * appears in English. With a fixed language, the translations into other languages are dropped.
 *
 * The build fails if the language or the text does not exist, or if the image has two
 * translations of one text into one language. With a fixed language, it only finds this for
 * the language of the image.
 *
 * If the English text is a format string, the translation has to have the same conversions in
 * the same order, for example `%d` and `%s`. Otherwise Reins stays off, see
 * @ref reins_configuration_errors.
 *
 * @param _code   Code of the language, such as `de`, see REINS_LANGUAGE_DEFINE()
 * @param _id     Identifier of the text, see REINS_TEXT_DEFINE()
 * @param _string Translation, in UTF-8
 */
#define REINS_TRANSLATION_DEFINE(_code, _id, _string)                                              \
	_REINS_IF_LANGUAGE(                                                                        \
		_code, (extern const Z_DECL_ALIGN(struct reins_language) _reins_language_##_code;  \
			REINS_TEXT_DECLARE(_id);                                                   \
			const STRUCT_SECTION_ITERABLE(reins_translation,                           \
						      _reins_translation_##_code##_##_id) = {      \
				.language = &_reins_language_##_code,                              \
				.text = &_id,                                                      \
				.string = _string,                                                 \
			}))

/** @brief The forms of a text with a number in one language, NULL for a form that is missing */
struct reins_plural_forms {
	/** Text for #REINS_PLURAL_ZERO */
	const char *zero;
	/** Text for #REINS_PLURAL_ONE */
	const char *one;
	/** Text for #REINS_PLURAL_TWO */
	const char *two;
	/** Text for #REINS_PLURAL_FEW */
	const char *few;
	/** Text for #REINS_PLURAL_MANY */
	const char *many;
	/** Text for #REINS_PLURAL_OTHER, and for each form that is missing. Always needed. */
	const char *other;
};

/**
 * @brief A text with a number in another language. Define it with
 * REINS_TRANSLATION_PLURAL_DEFINE().
 */
struct reins_translation_plural {
	/** Language of the forms */
	const struct reins_language *language;
	/** The text that they translate */
	const struct reins_text_plural *text;
	/** The translation, in UTF-8 */
	struct reins_plural_forms forms;
};

/* C++ makes a constant local to its file without this declaration. */
#define _REINS_TRANSLATION_PLURAL_DECLARE(_code, _id)                                              \
	extern const Z_DECL_ALIGN(struct reins_translation_plural)                                 \
		_reins_translation_##_code##_##_id

/**
 * @brief Translate a text with a number
 *
 * This is REINS_TRANSLATION_DEFINE() for a text of REINS_TEXT_PLURAL_DEFINE(). Give each form that
 * the language uses, by its name:
 *
 * @code{.c}
 * REINS_TRANSLATION_PLURAL_DEFINE(de, minutes_left, .one = "Noch %d Minute",
 *				   .other = "Noch %d Minuten");
 * @endcode
 *
 * The form "other" has to have the same conversions as the English "other", in the same order.
 * Each other form can leave out the last ones. Otherwise Reins stays off, see
 * @ref reins_configuration_errors. In some languages, the form "one" is also for numbers such as
 * 21. Then it needs the number.
 *
 * @param _code Code of the language, such as `de`, see REINS_LANGUAGE_DEFINE()
 * @param _id   Identifier of the text, see REINS_TEXT_PLURAL_DEFINE()
 * @param ...   Members of struct reins_plural_forms. C++ needs them in the order of the struct.
 */
#define REINS_TRANSLATION_PLURAL_DEFINE(_code, _id, ...)                                           \
	_REINS_IF_LANGUAGE(                                                                        \
		_code,                                                                             \
		(extern const Z_DECL_ALIGN(struct reins_language) _reins_language_##_code;         \
		 REINS_TEXT_PLURAL_DECLARE(_id); _REINS_TRANSLATION_PLURAL_DECLARE(_code, _id);    \
		 const STRUCT_SECTION_ITERABLE(reins_translation_plural,                           \
					       _reins_translation_##_code##_##_id) = {             \
			 .language = &_reins_language_##_code,                                     \
			 .text = &_id,                                                             \
			 .forms = {__VA_ARGS__},                                                   \
		 }))

/** @brief Message of reins_language_chan */
struct reins_language_msg {
	/** Code of the current language */
	char code[REINS_LANGUAGE_CODE_MAX + 1];
};

/**
 * @brief Tells that the language has changed
 *
 * When Reins publishes, the visible page, the status bar and the dialog already show the new
 * texts, see reins_lvgl_set_text(). A page that formats texts itself watches this channel and
 * formats them again. During a page transition, Reins waits for its end.
 *
 * Reins publishes on the UI thread, so listeners run there, without the lock of the toolkit.
 * Several fast changes can result in one message with the last language. Only Reins publishes
 * on this channel. Before the first change, the message has the default language.
 *
 * This channel needs @kconfig{CONFIG_REINS_LANGUAGE_SWITCHABLE}. The macros below work without it.
 */
#if defined(CONFIG_REINS_LANGUAGE_SWITCHABLE) || defined(__DOXYGEN__)
ZBUS_CHAN_DECLARE(reins_language_chan);
#endif

/**
 * @brief Let a page watch the language
 *
 * After reins_page::open and after each change of the language, Reins calls
 * reins_page::update, with a channel for which reins_is_language_chan() is true. This is
 * REINS_PAGE_WATCH() for reins_language_chan. With a fixed language, it adds nothing to the
 * image, and Reins does not make these calls. So format the texts in reins_page::open, too.
 *
 * @param _app  Name of the app, without quotes
 * @param _page Name of the page, without quotes
 */
#if defined(CONFIG_REINS_LANGUAGE_SWITCHABLE) || defined(__DOXYGEN__)
#define REINS_PAGE_WATCH_LANGUAGE(_app, _page) REINS_PAGE_WATCH(_app, _page, reins_language_chan)
#else
#define REINS_PAGE_WATCH_LANGUAGE(_app, _page) BUILD_ASSERT(true)
#endif

/**
 * @brief Define a function that is called after each change of the language
 *
 * For code that is not a page, such as a service. This is a listener of reins_language_chan, so
 * the function runs on the UI thread, without the lock of the toolkit. With a fixed language, it
 * adds nothing to the image.
 *
 * @param _name     Name of the listener
 * @param _callback Function, as for `ZBUS_LISTENER_DEFINE()`
 */
#if defined(CONFIG_REINS_LANGUAGE_SWITCHABLE) || defined(__DOXYGEN__)
#define REINS_LANGUAGE_LISTENER_DEFINE(_name, _callback)                                           \
	ZBUS_LISTENER_DEFINE(_name, _callback);                                                    \
	ZBUS_CHAN_ADD_OBS(reins_language_chan, _name, 0)
#else
/* Uses the function, so that the compiler does not warn about it, and then drops both. */
#define REINS_LANGUAGE_LISTENER_DEFINE(_name, _callback)                                           \
	static void (*const _name)(const struct zbus_channel *) __maybe_unused = _callback
#endif

/**
 * @brief Is this the channel of the language?
 *
 * For reins_page::update. With a fixed language, it is always false, and the compiler removes the
 * code that depends on it.
 *
 * @param channel Channel, or NULL
 */
static inline bool reins_is_language_chan(const struct zbus_channel *channel)
{
#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
	return channel == &reins_language_chan;
#else
	ARG_UNUSED(channel);

	return false;
#endif
}

/**
 * @brief Change the language
 *
 * The change applies at once. Reins announces it on reins_language_chan, and saves it after
 * @kconfig{CONFIG_REINS_SETTINGS_SAVE_DELAY}. This function does not wait for that, and any
 * thread can call it. It is not for interrupts.
 *
 * To save at once, for example before a restart, call settings_save_subtree() with "reins".
 *
 * @param code Code of a language of the image
 *
 * With a fixed language, only the code of this language succeeds.
 *
 * @retval 0       On success, also if this language is already the current one
 * @retval -EINVAL @p code is NULL
 * @retval -ENOENT The image does not have this language, and nothing changes
 */
int reins_language_set(const char *code);

/**
 * @brief Get the current language
 *
 * @return The language, never NULL
 */
const struct reins_language *reins_language_get(void);

/**
 * @brief Find a language of the image
 *
 * @param code Code of the language
 *
 * @return The language, or NULL if the image does not have it
 */
const struct reins_language *reins_language_find(const char *code);

/**
 * @brief Get the languages of the image one after the other, sorted by their code
 *
 * @param prev The language from the last call, or NULL to get the first one
 *
 * @return The next language, or NULL after the last one
 */
const struct reins_language *reins_language_next(const struct reins_language *prev);

/**
 * @brief Find the translation of a text into a language
 *
 * Use reins_text() to show a text. This function is for checks, such as a test that all texts
 * of the image have a translation.
 *
 * @param language Language of the image
 * @param text     The text
 *
 * @return The translation, or NULL if there is none
 */
const char *reins_translation_find(const struct reins_language *language,
				   const struct reins_text *text);

/**
 * @brief Find the translation of a text with a number into a language
 *
 * Use reins_text_plural() to show a text. This function is for checks, as
 * reins_translation_find().
 *
 * @param language Language of the image
 * @param text     The text
 *
 * @return The translation, or NULL if there is none
 */
const struct reins_translation_plural *
reins_translation_plural_find(const struct reins_language *language,
			      const struct reins_text_plural *text);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_LANGUAGE_H_ */
