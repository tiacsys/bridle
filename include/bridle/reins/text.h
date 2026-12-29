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

#include <zephyr/sys/iterable_sections.h>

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
 * The identifier is a global symbol, so it has to be unique in the image.
 *
 * @param _id      Identifier, and name of the variable
 * @param _english English text
 * @param ...      Optional comment for translators, not part of the image
 */
#define REINS_TEXT_DEFINE(_id, _english, ...)                                                      \
	extern const Z_DECL_ALIGN(struct reins_text) _id;                                          \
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
 * There are no translations yet, so this is always the English text, also if
 * reins_language_get() is another language.
 *
 * @param text Text, must not be NULL
 *
 * @return The text, never NULL
 */
const char *reins_text(const struct reins_text *text);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_TEXT_H_ */
