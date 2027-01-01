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
#include <bridle/reins/page.h>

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

/**
 * @brief A backend
 *
 * Apart from `init` and `work_queue`, all functions run on the UI thread.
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
	 * @brief Create an empty container that is not visible yet
	 *
	 * @return The container, or NULL if there is not enough memory
	 */
	void *(*container_create)(const struct reins_page *page);

	/** @brief Make a container visible, in place of the current one */
	void (*container_show)(void *container);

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

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKEND_H_ */
