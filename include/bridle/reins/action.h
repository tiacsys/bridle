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

#include <stdint.h>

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

/** Move the focus to the previous element */
#define REINS_ACTION_PREVIOUS 0x0001
/** Move the focus to the next element */
#define REINS_ACTION_NEXT     0x0002
/** Use the element that has the focus */
#define REINS_ACTION_SELECT   0x0003
/** Go back to the previous page */
#define REINS_ACTION_BACK     0x0004
/** Go to the home page, a page never receives this action */
#define REINS_ACTION_HOME     0x0005

/** First code for the actions of a product, all codes below belong to Reins */
#define REINS_ACTION_PRODUCT 0x1000

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_ACTION_H_ */
