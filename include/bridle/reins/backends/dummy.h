/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Backend of Reins without a display, for tests.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_DUMMY_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_DUMMY_H_

#include <stdbool.h>
#include <stdint.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>
#include <bridle/reins/page.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Testing apps without a display
 * @defgroup reins_backend_dummy Dummy backend
 * @ingroup  reins_backend
 * @since    4.6
 * @version  0.1.0
 *
 * These functions are for the thread of a test. Do not call them in a callback
 * of a page, because some of them wait for the UI thread.
 * @{
 */

/**
 * @brief Wait until Reins has handled all requests
 *
 * Returns at once if Reins is off.
 */
void reins_dummy_sync(void);

/**
 * @brief Get the page that is visible
 *
 * @return The page, or NULL if there is none
 */
const struct reins_page *reins_dummy_visible(void);

/**
 * @brief Send an action, as if the user had pressed a key
 *
 * Waits until the action and the page change that may follow are done.
 *
 * @param action Action
 *
 * @return true if the page or Reins has handled the action
 */
bool reins_dummy_action(reins_action_t action);

/**
 * @brief Move the focus on the visible page
 *
 * @param position New position
 */
void reins_dummy_focus_set(uint16_t position);

/**
 * @brief Get the position of the focus on the visible page
 *
 * @return The position, or 0 if no page is visible
 */
uint16_t reins_dummy_focus_get(void);

/**
 * @brief Get what the status bar shows, in one line
 *
 * For example `[home] Bake | 12:45 | 180 °C`: the control if there is one, the title of
 * the page, and the items, starting with the highest priority. In contrast to a real
 * display, there is always enough space for all items.
 *
 * Needs @kconfig{CONFIG_REINS_STATUS_BAR_BRIDLE}, which is off by default without a display.
 *
 * @return The line, or "" if the bar is not visible
 */
const char *reins_dummy_status_bar(void);

/**
 * @brief Get the dialog that is visible
 *
 * @return What the backend has to show, or NULL if no dialog is visible
 */
const struct reins_dialog_view *reins_dummy_dialog(void);

/**
 * @brief Answer the visible dialog, as if the user had chosen the answer
 *
 * Waits until the callback is done. Needs @kconfig{CONFIG_REINS_DIALOG}.
 *
 * @param answer See #reins_dialog_cb_t
 */
void reins_dummy_dialog_answer(int answer);

/**
 * @brief Move the focus in the visible dialog
 *
 * @param position New position
 */
void reins_dummy_dialog_focus_set(uint16_t position);

/**
 * @brief The functions of this backend
 *
 * A test can define #reins_backend itself and forward the calls to this one,
 * for example to simulate an error.
 */
extern const struct reins_backend reins_dummy_backend;

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_DUMMY_H_ */
