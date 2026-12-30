/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/util.h>
#include <zephyr/sys/clock.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>
#include <bridle/reins/dialog.h>
#include <bridle/reins/page.h>

/**
 * @brief Check the configuration of the image
 *
 * Logs every error, not only the first one: a missing home page or default page, an app or
 * page without a title, a page without an open callback, a page that watches a channel without
 * an update callback, a page with several versions that is missing, two actions with the same
 * code, a translation or a form of a text with a number that takes other arguments than the English
 * text, and a default language that the image does not have.
 *
 * @return Number of errors
 */
int reins_registry_check(void);

/** @brief Do two format strings take the same arguments? */
bool reins_formats_match(const char *english, const char *translation);

/**
 * @brief Can a form of a text with a number take the arguments of the English "other"?
 *
 * The form can leave out the last conversions, because printf() ignores the arguments that are
 * left. It cannot leave out others, because then the next conversion gets a wrong argument.
 */
bool reins_format_fits(const char *other, const char *form);

/**
 * @brief Keep other threads away from the toolkit, until reins_ui_unlock()
 *
 * Every work item of Reins on the UI thread does this first. Never call it with a spinlock,
 * because it can wait.
 */
static inline void reins_ui_lock(void)
{
	if (reins_backend.lock != NULL) {
		reins_backend.lock();
	}
}

/** @brief Let other threads use the toolkit again */
static inline void reins_ui_unlock(void)
{
	if (reins_backend.unlock != NULL) {
		reins_backend.unlock();
	}
}

/**
 * @brief Is a page change waiting or running? Only on the UI thread.
 *
 * If so, actions have to wait. Do not submit the work again in the meantime, because a
 * transition takes a long time. The core calls reins_input_wake() after it.
 */
bool reins_core_page_change_first(void);

/* Time until the next try if somebody else uses a channel. Not 0, so that a sender with a lower
 * priority than the UI thread can finish.
 */
#define REINS_BUSY_DELAY K_MSEC(5)

/**
 * @brief Let the UI thread look for work that it has missed
 *
 * A work queue refuses work while it is drained, which the dummy backend does. The requests
 * themselves are not lost, only nobody handles them. So call this afterwards.
 */
void reins_core_wake(void);

/** @brief Let the UI thread run the state machine. From any thread and any interrupt. */
void reins_core_submit(void);

/** @brief Can this page open a dialog? It is open, and not closing. Only on the UI thread. */
bool reins_core_takes_dialogs(const struct reins_page_context *ctx);

/** @brief Has Reins started, and is it not switched off after an error? */
bool reins_core_is_on(void);

/** @brief The user has triggered an action. Only on the UI thread. */
void reins_core_trigger(reins_action_t action);

/**
 * @brief Has the home page opened, and is no page change waiting or running?
 *
 * Only on the UI thread.
 */
bool reins_core_is_idle(void);

/** @brief Get the visible page, or NULL. During a transition the new one. Only on the UI thread. */
const struct reins_page *reins_core_visible(void);

/** @brief Get the context of the visible page, or NULL. Only on the UI thread. */
struct reins_page_context *reins_core_visible_context(void);

/**
 * @brief Decide whether a page has to show a button that leads back
 *
 * @param depth       Number of steps back to the home page
 * @param offers_back The device offers #REINS_ACTION_BACK on this page
 * @param offers_home The device offers #REINS_ACTION_HOME on this page
 */
bool reins_core_back_button_needed(uint8_t depth, bool offers_back, bool offers_home);

#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE

/**
 * @brief Load the settings of Reins. Only on the UI thread, once, before the first page opens.
 *
 * Only the tree of Reins is loaded, the settings of others are left alone.
 */
void reins_settings_start(void);

/** @brief Submit the work that could not be submitted before, see reins_core_wake() */
void reins_settings_wake(void);

/**
 * @brief Show another language without choosing it, so it is not saved
 *
 * @param code Code of the language, or NULL to show the chosen one again
 *
 * @retval 0       On success
 * @retval -ENOENT The image does not have this language
 */
int reins_settings_preview(const char *code);

/** @brief Is a change of the language not yet announced? */
bool reins_settings_announcing(void);

/** @brief Is a page transition running? Only on the UI thread. */
bool reins_core_in_transition(void);

/**
 * @brief Show the texts of the visible page, the dialog and the status bar in the current
 * language
 *
 * Only on the UI thread, with the lock of the toolkit, and not during a transition.
 */
void reins_core_show_language(void);

#ifdef CONFIG_ZTEST
/** @brief Forget the language, as after a restart. Only for tests, while nothing is pending. */
void reins_settings_forget(void);
#endif

#else

static inline void reins_settings_start(void)
{
}

static inline void reins_settings_wake(void)
{
}

static inline bool reins_settings_announcing(void)
{
	return false;
}

#endif /* CONFIG_REINS_LANGUAGE_SWITCHABLE */

#ifdef CONFIG_REINS_WATCH

/** @brief Switch on the listener of a page. Only on the UI thread. */
void reins_watch_start(const struct reins_page *page);

/** @brief Switch off the listener of a page and forget all changes. Only on the UI thread. */
void reins_watch_stop(const struct reins_page *page);

/** @brief Call `update` once for each watched channel. Only on the UI thread. */
void reins_watch_update_all(struct reins_page_context *ctx);

/** @brief Submit the work item that looks for changes */
void reins_watch_wake(void);

/**
 * @brief Let the visible page take the changes that wait, at once
 *
 * Only on the UI thread, with the lock of the toolkit.
 */
void reins_watch_update_changed(void);

/**
 * @brief Look for observers of zbus channels that are never called, and log them
 *
 * @return Number of such observers
 */
int reins_watch_check(void);

#else

static inline void reins_watch_start(const struct reins_page *page)
{
	ARG_UNUSED(page);
}

static inline void reins_watch_stop(const struct reins_page *page)
{
	ARG_UNUSED(page);
}

static inline void reins_watch_update_all(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);
}

static inline void reins_watch_wake(void)
{
}

static inline void reins_watch_update_changed(void)
{
}

static inline int reins_watch_check(void)
{
	return 0;
}

#endif /* CONFIG_REINS_WATCH */

/**
 * @brief Save a screenshot on the PC
 *
 * @param path Name of the file
 *
 * @retval 0        On success
 * @retval -ENOTSUP The display does not use RGB565
 * @retval -EIO     The file cannot be written
 */
int reins_capture(const char *path);

#ifdef CONFIG_REINS_SHELL_TIME
/** @brief A command has answered, so the time stops until the next one */
void reins_shell_time_stop(void);
#else
static inline void reins_shell_time_stop(void)
{
}
#endif

#ifdef CONFIG_REINS_INPUT

/**
 * @brief Start to pass input events to the backend
 *
 * Call this when the backend is ready. Until then, all events are ignored.
 */
void reins_input_start(void);

/** @brief Handle the actions that have waited for a page change */
void reins_input_wake(void);

/** @brief Does the devicetree map an input to this action? */
bool reins_input_offers(reins_action_t action);

/** @brief Drop all actions that wait, for example because the user has not seen what they reach */
void reins_input_flush(void);

#else

static inline void reins_input_start(void)
{
}

static inline void reins_input_wake(void)
{
}

static inline void reins_input_flush(void)
{
}

static inline bool reins_input_offers(reins_action_t action)
{
	ARG_UNUSED(action);

	return false;
}

#endif /* CONFIG_REINS_INPUT */

#ifdef CONFIG_REINS_STATUS_BAR

/**
 * @brief Show the status bar for a page, or hide it. Only on the UI thread.
 *
 * @param ctx The page that is about to become visible, or NULL if there is none
 */
void reins_status_bar_show(const struct reins_page_context *ctx);

/** @brief Submit the work item that asks the items, if somebody has requested it */
void reins_status_bar_wake(void);

#else

static inline void reins_status_bar_wake(void)
{
}

static inline void reins_status_bar_show(const struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);
}

#endif /* CONFIG_REINS_STATUS_BAR */

/** @brief Get the action of the control in the status bar, or 0 if there is no control */
static inline reins_action_t reins_status_bar_control(void)
{
	if (IS_ENABLED(CONFIG_REINS_STATUS_BAR_CONTROL_HOME)) {
		return REINS_ACTION_HOME;
	}

	return IS_ENABLED(CONFIG_REINS_STATUS_BAR_CONTROL_BACK) ? REINS_ACTION_BACK : 0;
}

/** @brief What a visible dialog does with an action */
enum reins_dialog_take {
	/** There is no dialog, so the page and Reins handle the action */
	REINS_DIALOG_TAKE_NONE,
	/** The dialog has handled it, or ignores it */
	REINS_DIALOG_TAKE_DONE,
	/** The backend can use it in the dialog, for example to move the focus */
	REINS_DIALOG_TAKE_PASS,
	/** The dialog of a page closes, and the user goes home */
	REINS_DIALOG_TAKE_HOME,
};

#ifdef CONFIG_REINS_DIALOG

/** @brief Handle what has happened: call the callbacks of all dialogs that have an answer */
void reins_dialog_finish(void);

/**
 * @brief Show the most important dialog, or hide the one that is not wanted any more
 *
 * Only while no page change is running.
 *
 * @param ctx The visible page, or NULL
 *
 * @return true if a dialog is visible
 */
bool reins_dialog_update(const struct reins_page_context *ctx);

/** @brief Cancel the dialog of a page, while the page still exists */
void reins_dialog_page_closes(const struct reins_page_context *ctx);

/** @brief Cancel all dialogs, because Reins switches off */
void reins_dialog_off(void);

/** @brief Does reins_dialog_update() have something to do? Actions wait for it. */
bool reins_dialog_is_busy(void);

/** @brief Let the visible dialog handle an action */
enum reins_dialog_take reins_dialog_take_action(reins_action_t action);

/** @brief Get the visible dialog, or NULL. Only on the UI thread. */
const struct reins_dialog *reins_dialog_visible(bool *system);

#else

static inline void reins_dialog_finish(void)
{
}

static inline bool reins_dialog_update(const struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return false;
}

static inline void reins_dialog_page_closes(const struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);
}

static inline void reins_dialog_off(void)
{
}

static inline bool reins_dialog_is_busy(void)
{
	return false;
}

static inline enum reins_dialog_take reins_dialog_take_action(reins_action_t action)
{
	ARG_UNUSED(action);

	return REINS_DIALOG_TAKE_NONE;
}

#endif /* CONFIG_REINS_DIALOG */

#endif /* BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_ */
