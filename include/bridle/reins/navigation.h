/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Navigation between the pages of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_NAVIGATION_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_NAVIGATION_H_

#include <stdbool.h>
#include <stddef.h>

#include <bridle/reins/page.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Getting from one page to the next
 * @defgroup reins_navigation Navigation
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 *
 * These functions can be called from any thread, but not from an interrupt.
 * They only store a request and return at once. The page changes later on the
 * UI thread, after the running callback. If there are several requests until
 * then, the last one wins.
 *
 * A return value of 0 means that the request is stored, not that the page is
 * open.
 * @{
 */

/**
 * @brief Open a page, and keep the current one on the back stack
 *
 * Nothing happens if the page is already visible with the same arguments. To
 * open the home page without arguments is the same as reins_home().
 *
 * @param name      Name such as `bake/main`, or `bake` for the default page
 * @param args      Arguments, they are copied. NULL if there are none.
 * @param args_size Size of the arguments in bytes
 *
 * @retval 0        The request is stored
 * @retval -ENOENT  The page is not part of the image
 * @retval -EINVAL  There is a size, but no arguments
 * @retval -EMSGSIZE The arguments are larger than CONFIG_REINS_ARGS_SIZE
 * @retval -ENODEV  Reins has not started yet, see REINS_STARTUP_DEFINE(), or it is off
 *                  because of an error, see the log
 */
int reins_open(const char *name, const void *args, size_t args_size);

/**
 * @brief Open a page instead of the current one
 *
 * Like reins_open(), but the current page is not kept on the back stack.
 *
 * @param name      Name such as `bake/main`, or `bake` for the default page
 * @param args      Arguments, they are copied. NULL if there are none.
 * @param args_size Size of the arguments in bytes
 *
 * @return The same values as reins_open()
 */
int reins_replace(const char *name, const void *args, size_t args_size);

/**
 * @brief Go back to the previous page
 *
 * This does not ask the page, unlike #REINS_ACTION_BACK. On the home page, nothing
 * happens.
 *
 * If the back stack is empty, the page was opened from the home page or directly, for
 * example by a service. Then the default page of its app opens without arguments, and
 * from there back leads to the home page. If the page is the default page itself, or
 * @kconfig{CONFIG_REINS_BACK_TO_OPENER} is enabled, the home page opens at once.
 *
 * @retval 0       The request is stored
 * @retval -ENODEV Reins has not started yet, or it is off because of an error
 */
int reins_back(void);

/**
 * @brief Go to the home page, and clear the back stack
 *
 * @retval 0       The request is stored
 * @retval -ENODEV Reins has not started yet, or it is off because of an error
 */
int reins_home(void);

/**
 * @brief Does a page have to show a button that leads back?
 *
 * The answer is false if there is another way back: the page is the home page, the
 * device offers #REINS_ACTION_BACK, or back leads to the home page and the
 * device offers #REINS_ACTION_HOME. The control of the status bar only counts if the page
 * does not hide the bar.
 *
 * The layouts ask this themselves. A page needs it only if it does not use one.
 * Unlike the other functions, it can only be called on the UI thread.
 *
 * @param ctx The open page
 *
 * @return true if the page has to show the button
 */
bool reins_needs_back_button(const struct reins_page_context *ctx);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_NAVIGATION_H_ */
