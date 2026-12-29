/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Codes of the actions of Reins, for C and devicetree.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_DT_BINDINGS_REINS_ACTION_H_
#define BRIDLE_INCLUDE_BRIDLE_DT_BINDINGS_REINS_ACTION_H_

/**
 * @addtogroup reins_action
 * @{
 */

/** Move the focus to the previous element, or make a value smaller */
#define REINS_ACTION_PREVIOUS 0x0001
/** Move the focus to the next element, or make a value larger */
#define REINS_ACTION_NEXT     0x0002
/** Use the element that has the focus, or start and end editing its value */
#define REINS_ACTION_SELECT   0x0003
/** End editing, or go back as reins_back() does, unless the page handles it */
#define REINS_ACTION_BACK     0x0004
/** Go to the home page, a page never receives this action */
#define REINS_ACTION_HOME     0x0005
/** Move the focus up, or up inside the element that the user edits */
#define REINS_ACTION_UP       0x0006
/** Move the focus down, or down inside the element that the user edits */
#define REINS_ACTION_DOWN     0x0007
/** Move the focus to the left, or to the left inside the element that the user edits */
#define REINS_ACTION_LEFT     0x0008
/** Move the focus to the right, or to the right inside the element that the user edits */
#define REINS_ACTION_RIGHT    0x0009

/** First code for the actions of a product, all codes below belong to Reins */
#define REINS_ACTION_PRODUCT 0x1000

/** @} */

#endif /* BRIDLE_INCLUDE_BRIDLE_DT_BINDINGS_REINS_ACTION_H_ */
