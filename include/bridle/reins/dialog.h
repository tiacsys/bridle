/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Ready-made dialogs of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_DIALOG_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_DIALOG_H_

#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

#include <bridle/reins/page.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Tell the user something, or ask for a decision
 * @defgroup reins_dialog Dialogs
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 *
 * A caller says what to say or ask, and Reins decides how it looks. There are two places
 * that a dialog can come from: a page, see reins_dialog_open(), and the rest of the
 * firmware, see reins_dialog_open_system(). Only one dialog is visible at a time.
 *
 * Needs @kconfig{CONFIG_REINS_DIALOG}.
 * @{
 */

/** @brief What a dialog asks for */
enum reins_dialog_kind {
	/** Something that the user has to know, with one button */
	REINS_DIALOG_MESSAGE,
	/** A question with the answers yes and no */
	REINS_DIALOG_CONFIRM,
	/** A list of answers */
	REINS_DIALOG_CHOICE,
};

/** @brief The answer of a dialog that the user has not answered */
#define REINS_DIALOG_CANCELLED (-1)

/** @brief The answer of a message */
#define REINS_DIALOG_OK 0

/** @brief The answer of a confirmation: yes */
#define REINS_DIALOG_YES 0

/** @brief The answer of a confirmation: no */
#define REINS_DIALOG_NO 1

/** @brief The highest priority of a system dialog */
#define REINS_DIALOG_PRIORITY_HIGHEST UINT8_MAX

/**
 * @brief Receives the answer of a dialog, on the UI thread
 *
 * It is called exactly once for each dialog that was opened without an error. It can open
 * pages and dialogs, and it has the same rules as the callbacks of a page: it must not
 * block.
 *
 * @param answer    #REINS_DIALOG_OK, #REINS_DIALOG_YES or #REINS_DIALOG_NO, the position of
 *                  the answer in reins_dialog::answers, or #REINS_DIALOG_CANCELLED
 * @param user_data reins_dialog::user_data
 */
typedef void (*reins_dialog_cb_t)(int answer, void *user_data);

/**
 * @brief Description of a dialog
 *
 * Reins copies this structure, but none of the strings and arrays that it points to. All
 * of them have to stay valid and unchanged until the callback. Without a callback, they
 * have to stay valid as long as the dialog can be open.
 *
 * Each string can be given as a text of REINS_TEXT_DEFINE() instead, with the member whose
 * name ends in `_id`. Then the dialog shows it in the current language, also if the language
 * changes while the dialog is open. If both members are set, the text counts. A string that
 * you have got from reins_text() stays in the language of that moment.
 */
struct reins_dialog {
	/** What it asks for */
	enum reins_dialog_kind kind;
	/** Short heading, or NULL */
	const char *title;
	/** The message or the question, or NULL if the title says it all */
	const char *text;
	/**
	 * The label of the button of a message, or of the button for yes. NULL means "OK" or
	 * "Yes", in the current language. A choice does not use it.
	 */
	const char *yes;
	/**
	 * The label of the button for no of a confirmation. NULL means "No", in the current
	 * language.
	 */
	const char *no;
	/**
	 * The answers of a choice. The first one has the focus at the start, so put an answer
	 * there that changes nothing, if there is one.
	 */
	const char *const *answers;
	/** Number of answers of a choice, at least 1 */
	size_t answer_count;
	/** Gets the answer, or NULL */
	reins_dialog_cb_t answered;
	/** For `answered` */
	void *user_data;
	/**
	 * After this many milliseconds, the dialog closes with #REINS_DIALOG_CANCELLED. The time
	 * starts when the dialog is opened, also if it is not visible yet. 0 means no limit.
	 */
	uint32_t timeout_ms;
	/** Text for #title, or NULL */
	const struct reins_text *title_id;
	/** Text for #text, or NULL */
	const struct reins_text *text_id;
	/** Text for #yes, or NULL */
	const struct reins_text *yes_id;
	/** Text for #no, or NULL */
	const struct reins_text *no_id;
	/** Texts for #answers, #answer_count of them, or NULL */
	const struct reins_text *const *answer_ids;
};

/**
 * @brief Open a dialog of a page
 *
 * It belongs to the page: it closes with #REINS_DIALOG_CANCELLED when the page closes, and
 * this happens before reins_page::close. The actions back and home cancel it, and home also
 * opens the home page. While it is visible, the page gets updates, but no actions and no
 * touch.
 *
 * It appears after the callback of the page has returned. A system dialog comes before it,
 * so it may have to wait.
 *
 * Only call this on the UI thread, for example in a callback of the page or of one of its
 * widgets. A page has at most one dialog.
 *
 * @param ctx    Context of the page
 * @param dialog Description of the dialog
 *
 * @return The id of the dialog, a positive number, for reins_dialog_close()
 * @retval -EINVAL    The description is not complete
 * @retval -EPERM     The caller is not on the UI thread
 * @retval -EBUSY     The page already has a dialog
 * @retval -ECANCELED The page is closing
 * @retval -ENOMEM    Not enough widget memory
 * @retval -ENODEV    Reins is off
 */
int reins_dialog_open(const struct reins_page_context *ctx, const struct reins_dialog *dialog);

/**
 * @brief Open a dialog of the system
 *
 * It stays when the page changes, and the user has to answer it: the actions back and home
 * have no effect. Only the most important one is visible. It covers all other system
 * dialogs of a lower priority, and the dialog of a page. Dialogs with the same priority
 * appear in the order in which they were opened.
 *
 * Any thread and any interrupt can call this, it never blocks. If there is not enough widget
 * memory, the dialog waits and Reins tries it again.
 *
 * @param dialog   Description of the dialog
 * @param priority A higher number is more important
 *
 * @return The id of the dialog, a positive number, for reins_dialog_close()
 * @retval -EINVAL The description is not complete
 * @retval -ENOSPC Too many dialogs wait, see @kconfig{CONFIG_REINS_DIALOG_WAITING}
 * @retval -ENODEV Reins is off
 */
int reins_dialog_open_system(const struct reins_dialog *dialog, uint8_t priority);

/**
 * @brief Close a dialog, for example because its reason is gone
 *
 * Its callback then gets #REINS_DIALOG_CANCELLED, on the UI thread. Any thread and any
 * interrupt can call this, it never blocks.
 *
 * @param id Id of the dialog
 *
 * @retval 0       The dialog closes, and the callback gets #REINS_DIALOG_CANCELLED
 * @retval -ENOENT There is no such dialog, or it already has an answer
 */
int reins_dialog_close(int id);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_DIALOG_H_ */
