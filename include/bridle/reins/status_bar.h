/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Status bar of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_STATUS_BAR_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_STATUS_BAR_H_

#include <stdint.h>

#include <zephyr/sys/iterable_sections.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    The line at the top of the display
 * @defgroup reins_status_bar Status bar
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 *
 * It shows the title of the page, a control that leads home or back, and items such as
 * the clock. Any part of the product can add an item. It only says what to show, and
 * Reins decides what that looks like.
 *
 * It needs @kconfig{CONFIG_REINS_STATUS_BAR}. Without it, items are never asked.
 * @{
 */

/** @brief An item. Define it with REINS_STATUS_ITEM_DEFINE(). */
struct reins_status_item {
	/** Id for tests, `status-` and the name of the item */
	const char *id;
	/**
	 * @brief Get the text of the item
	 *
	 * Runs on the UI thread and must not block. The text has to stay valid and
	 * must not change until Reins calls this function again.
	 *
	 * @return A short text, or NULL to hide the item
	 */
	const char *(*text)(void);
	/** Items with a higher number are more important */
	uint16_t priority;
};

/**
 * @brief Define an item of the status bar
 *
 * The item with the highest priority is at the end of the bar. If there is not enough
 * space, the items with the lowest priority disappear first.
 *
 * @param _name     Name, a C identifier without quotes
 * @param _priority Priority, 0 to 65535. The clock has
 *                  @kconfig{CONFIG_REINS_STATUS_CLOCK_PRIORITY}.
 * @param _text     Function that returns the text, see reins_status_item::text
 */
#define REINS_STATUS_ITEM_DEFINE(_name, _priority, _text)                                          \
	extern const struct reins_status_item _reins_status_item_##_name;                          \
	const STRUCT_SECTION_ITERABLE(reins_status_item, _reins_status_item_##_name) = {           \
		.id = "status-" #_name,                                                            \
		.text = _text,                                                                     \
		.priority = _priority,                                                             \
	}

#if defined(CONFIG_REINS_STATUS_BAR) || defined(__DOXYGEN__)

/**
 * @brief Ask all items for their text again
 *
 * Call this when the text of an item has changed, or after setting the system time.
 * It can be called from any thread and from an interrupt. It only stores a request, the
 * functions of the items run later on the UI thread. If the bar is not visible, nothing
 * happens. The items are always asked when a page opens.
 */
void reins_status_bar_refresh(void);

#else

static inline void reins_status_bar_refresh(void)
{
}

#endif

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_STATUS_BAR_H_ */
