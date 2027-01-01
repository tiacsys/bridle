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
#include <bridle/reins/page.h>

/**
 * @brief Check the configuration of the image
 *
 * Logs every error, not only the first one: a missing home page or default page, an app or
 * page without a title, a page without an open callback, a page that watches a channel without
 * an update callback, and two actions with the same code.
 *
 * @return Number of errors
 */
int reins_registry_check(void);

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

#else

static inline void reins_input_start(void)
{
}

static inline void reins_input_wake(void)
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

#endif /* BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_ */
