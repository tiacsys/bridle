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
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>
#ifdef CONFIG_REINS_WATCH
#include <zephyr/zbus/zbus.h>
#endif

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

/**
 * @brief Ask all items for their text again in a few milliseconds
 *
 * For an item that cannot get its value at the moment, because somebody else uses the
 * channel. It calls this in reins_status_item::text and returns its last text.
 */
void reins_status_bar_refresh_later(void);

#else

static inline void reins_status_bar_refresh(void)
{
}

static inline void reins_status_bar_refresh_later(void)
{
}

#endif

#if (defined(CONFIG_REINS_WATCH) && defined(CONFIG_REINS_STATUS_BAR)) || defined(__DOXYGEN__)

/** @cond INTERNAL_HIDDEN */

/* For the listeners of the items. From any thread, and from an interrupt. */
void reins_status_item_notify(const struct reins_status_item *item);

/** @endcond */

/**
 * @brief Let an item of the status bar watch a zbus channel
 *
 * After each change of the channel, Reins asks the items for their text again. The item reads
 * the channel in reins_status_item::text. If that fails because the channel is busy, it has
 * to call reins_status_bar_refresh_later(), otherwise the new value can get lost.
 *
 * Use this once for each channel. Needs @kconfig{CONFIG_REINS_WATCH}.
 *
 * @param _item    Name of the item, the first parameter of REINS_STATUS_ITEM_DEFINE()
 * @param _channel Name of the channel, the first parameter of `ZBUS_CHAN_DEFINE()`
 */
#define REINS_STATUS_ITEM_WATCH(_item, _channel)                                                   \
	extern const struct reins_status_item _reins_status_item_##_item;                          \
	extern const struct zbus_channel _channel;                                                 \
	static void _reins_status_notify_##_item##__##_channel(const struct zbus_channel *channel) \
	{                                                                                          \
		ARG_UNUSED(channel);                                                               \
		reins_status_item_notify(&_reins_status_item_##_item);                             \
	}                                                                                          \
	ZBUS_LISTENER_DEFINE(_reins_status_listener_##_item##__##_channel,                         \
			     _reins_status_notify_##_item##__##_channel);                          \
	ZBUS_CHAN_ADD_OBS(_channel, _reins_status_listener_##_item##__##_channel, 0)

#elif defined(CONFIG_REINS_WATCH)

/* Without a status bar, nobody asks the item, so a listener would be a waste of time. */
#define REINS_STATUS_ITEM_WATCH(_item, _channel) BUILD_ASSERT(true)

#else

#define REINS_STATUS_ITEM_WATCH(_item, _channel)                                                   \
	BUILD_ASSERT(false, "REINS_STATUS_ITEM_WATCH() needs CONFIG_REINS_WATCH")

#endif

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_STATUS_BAR_H_ */
