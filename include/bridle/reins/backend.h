/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Interface between the core of Reins and a toolkit.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BACKEND_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BACKEND_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>

#include <bridle/reins/action.h>
#include <bridle/reins/dialog.h>
#include <bridle/reins/page.h>
#include <bridle/reins/status_bar.h>
#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    What Reins needs from a toolkit, not meant for apps
 * @defgroup reins_backend Backend
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @brief What an element on the display is for */
enum reins_element_kind {
	/** Text that the user can only read */
	REINS_ELEMENT_TEXT,
	/** Button */
	REINS_ELEMENT_BUTTON,
	/** Number in a range, for example a slider or a progress bar */
	REINS_ELEMENT_VALUE,
	/** On or off */
	REINS_ELEMENT_SWITCH,
	/** One of several options */
	REINS_ELEMENT_CHOICE,
	/** Anything else that the user can operate */
	REINS_ELEMENT_OTHER,
};

/** @brief An element on the display, as the user sees it */
struct reins_element {
	/** Kind */
	enum reins_element_kind kind;
	/** Id for tests, or NULL if there is none. Only valid in the callback. */
	const char *id;
	/** Text, or NULL if there is none. Only valid in the callback. */
	const char *text;
	/**
	 * Second text, for example the value of a list row, or NULL if there is none.
	 * Only valid in the callback.
	 */
	const char *detail;
	/** Current value, 0 or 1 for a switch */
	int32_t value;
	/** The user can operate it */
	bool usable;
	/** It has the focus, and the user can see that */
	bool focused;
	/** The user is editing its value */
	bool editing;
};

/** @brief Receives the elements, one after the other */
typedef void (*reins_element_cb_t)(const struct reins_element *element, void *user_data);

/** @brief Why the user cannot read a text completely */
enum reins_fit_problem {
	/** It is larger than its space, and the user cannot scroll to the rest */
	REINS_FIT_CUT,
	/** It ends in dots */
	REINS_FIT_SHORTENED,
	/** Something else lies over it */
	REINS_FIT_COVERED,
};

/** @brief A text that the user cannot read completely */
struct reins_fit_finding {
	/** Reason */
	enum reins_fit_problem problem;
	/**
	 * Id for tests of the text, or of the closest element around it, or NULL if there is none.
	 * Only valid in the callback.
	 */
	const char *id;
	/** Text as the user sees it, with the dots. Only valid in the callback. */
	const char *text;
};

/** @brief Receives the findings, one after the other */
typedef void (*reins_fit_cb_t)(const struct reins_fit_finding *finding, void *user_data);

/** @brief What the status bar shows, apart from the items */
struct reins_status {
	/** Title of the page. It stays valid. */
	const char *title;
	/** #REINS_ACTION_HOME or #REINS_ACTION_BACK, or 0 if there is no control */
	reins_action_t control;
};

/** @brief Label of the button of a message, if the caller has none */
REINS_TEXT_DECLARE(reins_dialog_ok);
/** @brief Label of the button for yes, if the caller has none */
REINS_TEXT_DECLARE(reins_dialog_yes);
/** @brief Label of the button for no, if the caller has none */
REINS_TEXT_DECLARE(reins_dialog_no);
/** @brief Label of the answer that cancels, see reins_dialog_view::cancel */
REINS_TEXT_DECLARE(reins_dialog_cancel);

/** @brief A dialog that the backend has to show */
struct reins_dialog_view {
	/** What the caller has asked for. It stays valid while the dialog is visible. */
	const struct reins_dialog *dialog;
	/**
	 * A dialog of the system covers the whole display. A dialog of a page leaves the status
	 * bar free, so that the user can touch its control.
	 */
	bool system;
	/**
	 * Add an answer that cancels. This is set for a choice of a page if the device has no
	 * key for back.
	 */
	bool cancel;
	/** Position of the focus, 0 for a new dialog */
	uint16_t focus;
};

/** @brief Where a page change leads, for transitions */
enum reins_direction {
	/** To a new page */
	REINS_DIRECTION_FORWARD,
	/** Back to an earlier page, or to the home page */
	REINS_DIRECTION_BACKWARD,
};

/**
 * @brief A backend
 *
 * Apart from `init` and `work_queue`, all functions run on the UI thread, and between
 * `lock` and `unlock`.
 */
struct reins_backend {
	/**
	 * @brief Prepare the toolkit, called once before anything else
	 *
	 * @return 0 on success, or a negative error code. Reins then stays off.
	 */
	int (*init)(void);

	/** @brief Get the work queue whose thread is the UI thread */
	struct k_work_q *(*work_queue)(void);

	/**
	 * @brief Keep other threads away from the toolkit
	 *
	 * Optional, for a toolkit that other threads can use with a lock. Reins calls it on
	 * the UI thread before each piece of work: page changes, actions, updates, the status
	 * bar and shell commands. Startup handlers run without it.
	 *
	 * The callbacks of a page run while Reins holds the lock. So the same thread must be
	 * able to take it more than once.
	 */
	void (*lock)(void);

	/** @brief Release the lock. Optional, but only together with `lock`. */
	void (*unlock)(void);

	/**
	 * @brief Create an empty container that is not visible yet
	 *
	 * @return The container, or NULL if there is not enough memory
	 */
	void *(*container_create)(const struct reins_page *page);

	/** @brief Make a container visible, in place of the current one */
	void (*container_show)(void *container);

	/**
	 * @brief Start to move from the current container to another one
	 *
	 * Optional, for an animated page change. Reins only calls it if
	 * @kconfig{CONFIG_REINS_PAGE_TRANSITIONS} is enabled, which the backend selects.
	 *
	 * The function does not wait. When the transition is over, the backend calls
	 * reins_backend_transition_done(). Reins then calls container_show() with the new
	 * container, in which the backend cleans up, and deletes the old one. Until then:
	 *
	 * - Both containers exist. Only the new page gets updates.
	 * - Requests and actions wait. The backend itself ignores touch.
	 *
	 * @param from      The current container
	 * @param to        The new container, it is not visible yet
	 * @param direction Where the page change leads
	 *
	 * @return false if there is no transition this time, for example because there is not
	 *         enough memory. Reins then calls container_show() at once.
	 */
	bool (*transition_start)(void *from, void *to, enum reins_direction direction);

	/** @brief Delete a container with all its content */
	void (*container_delete)(void *container);

	/** @brief Get the position of the focus, to restore it after going back */
	uint16_t (*focus_get)(void *container);

	/** @brief Set the focus, to the last element if there are fewer */
	void (*focus_set)(void *container, uint16_t position);

	/**
	 * @brief The user has triggered an action with an input device
	 *
	 * The backend can use the action itself, for example while the user
	 * edits a value. Otherwise it calls reins_backend_action().
	 */
	void (*action)(reins_action_t action);

	/**
	 * @brief Show the status bar with this content, or hide it
	 *
	 * Optional. It is called before container_show() or transition_start(), and again when an
	 * item has changed. The backend asks each item for its text, see reins_status_item_next().
	 * If the user touches the control, it triggers the action of the control.
	 *
	 * The container of a page must leave space for the bar, unless the page hides it,
	 * see reins_page::hide_status_bar.
	 *
	 * @param status What to show, only valid during the call. NULL hides the bar.
	 */
	void (*status_bar_show)(const struct reins_status *status);

	/**
	 * @brief Show the texts of the page and of the dialog in the current language
	 *
	 * Optional. Reins calls it after reins_language_get() has changed, not during a
	 * transition. It calls status_bar_show() after it.
	 */
	void (*language_changed)(void);

#if defined(CONFIG_REINS_DIALOG) || defined(__DOXYGEN__)
	/**
	 * @brief Show a dialog above everything else
	 *
	 * Optional, together with `dialog_hide` and `dialog_focus_get`. Without them, Reins has no
	 * dialogs. Only used if @kconfig{CONFIG_REINS_DIALOG} is enabled. At most one dialog is
	 * shown at a time.
	 *
	 * From now on, the actions of the user belong to the dialog. The page below still gets
	 * updates and can create widgets, and below a dialog of the system the page can also
	 * change. A finger that is on the display must not reach the dialog. Draw the dialog
	 * before the function returns, because Reins then drops all actions that have waited.
	 *
	 * For an answer, call reins_backend_dialog_answer().
	 *
	 * @param view What to show, only valid during the call
	 *
	 * @return false if there is not enough memory, then nothing is left of the dialog
	 */
	bool (*dialog_show)(const struct reins_dialog_view *view);

	/** @brief Delete the visible dialog. The actions belong to the page again. */
	void (*dialog_hide)(void);

	/** @brief Get the position of the focus in the visible dialog */
	uint16_t (*dialog_focus_get)(void);

	/**
	 * @brief Is there enough memory to show this dialog? Nothing is left of it afterwards.
	 *
	 * Optional. Without it, the answer is yes.
	 *
	 * @param view The dialog
	 */
	bool (*dialog_fits)(const struct reins_dialog_view *view);
#endif

	/**
	 * @brief Draw all changes
	 *
	 * Optional, only used by the shell commands. They call it again until it
	 * returns true.
	 *
	 * @return false if something is still moving, for example while a page
	 *         scrolls. Endless animations do not count.
	 */
	bool (*settle)(void);

	/**
	 * @brief Report every element that the user sees, in the order of the page
	 *
	 * Optional, only used by the shell commands.
	 */
	void (*describe)(reins_element_cb_t callback, void *user_data);

	/**
	 * @brief Report every visible text that the user cannot read completely
	 *
	 * Optional, only used by the shell commands. A text that the user can reach by scrolling is
	 * complete. While a dialog is visible, this is only about the dialog.
	 */
	void (*check_fit)(reins_fit_cb_t callback, void *user_data);
};

/**
 * @brief The backend of this image
 *
 * Each backend defines this symbol, so there is always exactly one. Only the
 * one of the dummy backend can be replaced, see #reins_dummy_backend.
 */
extern const struct reins_backend reins_backend;

/**
 * @brief Pass an action to the core, only on the UI thread
 *
 * The visible page is asked first, except for #REINS_ACTION_HOME. If it does
 * not handle the action, the core takes care of back and home.
 *
 * @param action Action
 *
 * @return true if the page or the core has handled the action. If not, it is
 *         up to the backend, for example to move the focus.
 */
bool reins_backend_action(reins_action_t action);

/**
 * @brief The user has answered the visible dialog, only on the UI thread
 *
 * It only notes the answer and submits a work item, so the backend can call it from an event
 * of a widget of the dialog. Later calls for the same dialog have no effect.
 *
 * @param answer See #reins_dialog_cb_t
 */
void reins_backend_dialog_answer(int answer);

/**
 * @brief The transition is over
 *
 * A backend must call this after each transition that it has started, otherwise all page
 * changes and actions wait forever. It only submits a work item, so any thread, any interrupt
 * and the callback of an animation can call it.
 */
void reins_backend_transition_done(void);

/**
 * @brief Get the next item of the status bar, from the highest priority to the lowest
 *
 * Items with the same priority are sorted by their id.
 *
 * @param prev Previous item, or NULL to get the first one
 *
 * @return The next item, or NULL after the last one
 */
const struct reins_status_item *reins_status_item_next(const struct reins_status_item *prev);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKEND_H_ */
