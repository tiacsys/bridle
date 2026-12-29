/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_ACTION_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_ACTION_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/toolchain.h>

#include <bridle/dt-bindings/reins/action.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    What the user wants to do, independent of the input device
 * @defgroup reins_action Actions
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

/** @brief Code of an action */
typedef uint16_t reins_action_t;

/** @brief An action with a name. Define it with REINS_ACTION_DEFINE(). */
struct reins_action {
	/** Name for the log */
	const char *name;
	/** Code */
	reins_action_t code;
};

/**
 * @brief Define an action of a product
 *
 * The code has to be unique in the image, otherwise Reins does not start. Put it
 * into a header without C code, then the devicetree can use it, too.
 *
 * @param _name Name of the action, a C identifier without quotes
 * @param _code Code, #REINS_ACTION_PRODUCT or higher
 */
#define REINS_ACTION_DEFINE(_name, _code)                                                          \
	BUILD_ASSERT((_code) >= REINS_ACTION_PRODUCT && (_code) <= UINT16_MAX,                     \
		     "Code of action " #_name " is not in the range for products");                \
	extern const struct reins_action _reins_action_##_name;                                    \
	const STRUCT_SECTION_ITERABLE(reins_action, _reins_action_##_name) = {                     \
		.name = #_name,                                                                    \
		.code = (_code),                                                                   \
	}

/**
 * @brief Get the name of an action
 *
 * @param code Code of the action
 *
 * @return The name, or NULL if there is no action with this code
 */
const char *reins_action_name(reins_action_t code);

/**
 * @brief Does the device offer this action to the user?
 *
 * This is the case if an enabled node with the compatible `bridle,reins-actions`
 * maps an input to it, or if it is the control of the status bar. A page can hide the
 * bar, this does not change the answer. Any other touch does not count, because it has
 * no actions.
 *
 * With this, a page can show a button only if the device has no key for the same
 * purpose. It can be called from any thread, and the answer never changes.
 *
 * @param action Code of the action
 *
 * @return true if the user can trigger the action
 */
bool reins_can(reins_action_t action);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_ACTION_H_ */
