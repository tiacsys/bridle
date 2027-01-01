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
 * These need @kconfig{CONFIG_REINS_SETTINGS}.
 *
 * @{
 */

/** @brief Largest length of a language code, without the terminating zero */
#define REINS_LANGUAGE_CODE_MAX 15

/** @brief A language of the image. Define it with REINS_LANGUAGE_DEFINE(). */
struct reins_language {
	/** Code, such as "de" or "pt_BR" */
	const char *code;
	/** Name of the language in this language, such as "Deutsch" */
	const char *name;
};

/**
 * @brief Add a language to the image
 *
 * English, with the code "en", is always there. Each code can only be defined once.
 *
 * @param _code Code of the language, such as `de` or `pt_BR`, without quotes
 * @param _name Name of the language in this language, in UTF-8
 */
#define REINS_LANGUAGE_DEFINE(_code, _name)                                                        \
	BUILD_ASSERT(sizeof(#_code) <= REINS_LANGUAGE_CODE_MAX + 1, "Language code is too long");  \
	const STRUCT_SECTION_ITERABLE(reins_language, _reins_language_##_code) = {                 \
		.code = #_code,                                                                    \
		.name = _name,                                                                     \
	}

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
 * appears in English.
 *
 * The build fails if the language or the text does not exist, or if the image has two
 * translations of one text into one language.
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
	extern const Z_DECL_ALIGN(struct reins_language) _reins_language_##_code;                  \
	REINS_TEXT_DECLARE(_id);                                                                   \
	const STRUCT_SECTION_ITERABLE(reins_translation, _reins_translation_##_code##_##_id) = {   \
		.language = &_reins_language_##_code,                                              \
		.text = &_id,                                                                      \
		.string = _string,                                                                 \
	}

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
 */
ZBUS_CHAN_DECLARE(reins_language_chan);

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

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_LANGUAGE_H_ */
