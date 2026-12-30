/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Pages of Reins.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_PAGE_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_PAGE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/__assert.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>
#ifdef CONFIG_REINS_WATCH
#include <zephyr/zbus/zbus.h>
#endif

#include <bridle/reins/action.h>
#include <bridle/reins/app.h>
#include <bridle/reins/asset.h>
#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Declaring and listing pages
 * @defgroup reins_page Pages
 * @ingroup  reins
 * @since    4.6
 * @version  0.1.0
 * @{
 */

struct reins_page;
struct zbus_channel;
struct zbus_observer;

/**
 * @brief An open page
 *
 * It exists from just before `open` until just after `close`. Do not keep a
 * pointer to it, or to anything in it, for longer than that.
 */
struct reins_page_context {
	/** The page itself */
	const struct reins_page *page;
	/** Page state, zeroed before `open` */
	void *state;
	/** App state, shared by all pages of the app */
	void *app_state;
	/** Copy of the arguments, or NULL if there are none */
	const void *args;
	/** Size of the arguments in bytes */
	size_t args_size;
	/** Number of steps back to the home page, 0 for the home page itself */
	uint8_t depth;
	/** Container of the toolkit, use the function of the backend instead */
	void *container;
};

/**
 * @brief A page. Define it with REINS_PAGE_DEFINE().
 *
 * All callbacks run on the UI thread and must not block. During a page change,
 * the new page usually opens before the old one closes.
 */
struct reins_page {
	/** App that the page belongs to */
	const struct reins_app *app;
	/** Name within the app, the second part of `bake/main` */
	const char *name;
	/** Title that the user sees */
	const struct reins_text *title;
	/** Size of the page state in bytes */
	size_t state_size;
#if defined(CONFIG_REINS_WATCH) || defined(__DOXYGEN__)
	/** Listener of the page, set by REINS_PAGE_DEFINE() */
	const struct zbus_observer *listener;
#endif
	/** Position in lists, lower numbers come first */
	uint16_t order;
	/** Hide the status bar while the page is open, the page then gets the whole display */
	bool hide_status_bar;
	/**
	 * Large pictures that the page needs, made with REINS_ASSETS(), or NULL. Reins takes care
	 * of them, the page only says where the user sees them.
	 */
	const struct reins_asset *const *assets;

	/**
	 * @brief Create the content of the page, mandatory
	 *
	 * On an error, Reins deletes the container and does not call `close`.
	 * The previous page stays open, or opens again. If that is not possible
	 * either, the home page opens.
	 *
	 * @return 0 on success, or a negative error code
	 */
	int (*open)(struct reins_page_context *ctx);

	/**
	 * @brief Show the latest value of a channel, needed for REINS_PAGE_WATCH()
	 *
	 * Reins calls this once for each watched channel right after `open`, before
	 * the page is visible, and later when the channel has changed. Several
	 * changes can lead to a single call.
	 *
	 * Read the value with `zbus_chan_read(channel, &value, K_NO_WAIT)`, and return
	 * its error. If nobody has published a value yet, this is the initial value
	 * from `ZBUS_CHAN_DEFINE()`.
	 *
	 * @param ctx     The open page
	 * @param channel The channel that has changed
	 *
	 * @retval 0       On success
	 * @retval -EBUSY  Somebody else uses the channel, Reins calls again a few
	 *                 milliseconds later
	 * @retval -EAGAIN The same, after waiting for it
	 * @retval other   Any other error is only logged, once until the page closes
	 */
	int (*update)(struct reins_page_context *ctx, const struct zbus_channel *channel);

	/**
	 * @brief Handle an action, optional
	 *
	 * While the user edits a value, the element that has the focus receives
	 * the actions of Reins instead of the page, for example up, next, select
	 * and back. Actions of the product still come to the page.
	 *
	 * @return true if the page has handled the action. If not, Reins does
	 *         what it usually does, for example go back.
	 */
	bool (*action)(struct reins_page_context *ctx, reins_action_t action);

	/**
	 * @brief Release what `open` has acquired, optional
	 *
	 * Reins deletes the container with all its content afterwards.
	 */
	void (*close)(struct reins_page_context *ctx);
};

/** @cond INTERNAL_HIDDEN */

static inline void *z_reins_app_state(const struct reins_app *app,
				      const struct reins_page_context *ctx)
{
	__ASSERT(ctx->page->app == app, "Page %s/%s does not belong to the app %s",
		 ctx->page->app->name, ctx->page->name, app->name);
	ARG_UNUSED(app);

	return ctx->app_state;
}

/** @endcond */

/**
 * @brief Get the app state with its type
 *
 * The app needs REINS_APP_DECLARE(). With @kconfig{CONFIG_ASSERT}, an assertion fails if
 * the page belongs to another app.
 *
 * @param _app Name of the app, without quotes
 * @param _ctx The open page, a pointer to struct reins_page_context
 *
 * @return Pointer to the app state
 */
#define REINS_APP_STATE(_app, _ctx)                                                                \
	((_reins_app_state_type_##_app *)z_reins_app_state(&_reins_app_##_app, _ctx))

/** Alignment of the page state in bytes */
#define REINS_PAGE_STATE_ALIGN 8

/** @cond INTERNAL_HIDDEN */

#ifdef CONFIG_REINS_WATCH

/* A channel that a page watches */
struct reins_page_watch {
	const struct reins_page *page;
	const struct zbus_channel *channel;
	/* Not 0 if the channel has changed since the last update */
	atomic_t *changed;
};

/* For the listeners of the pages. From any thread, and from an interrupt. */
void reins_page_notify(const struct reins_page *page, const struct zbus_channel *channel);

/*
 * A listener only learns which channel has changed, but not which listener it is. So each page
 * needs a function of its own. The page switches the listener on when it opens.
 */
#define Z_REINS_PAGE_LISTENER_DEFINE(_app, _name)                                                  \
	static void _reins_page_notify_##_app##__##_name(const struct zbus_channel *channel)       \
	{                                                                                          \
		reins_page_notify(&_reins_page_##_app##__##_name, channel);                        \
	}                                                                                          \
	ZBUS_LISTENER_DEFINE_WITH_ENABLE(_reins_page_listener_##_app##__##_name,                   \
					 _reins_page_notify_##_app##__##_name, false);
#define Z_REINS_PAGE_LISTENER_INIT(_app, _name) .listener = &_reins_page_listener_##_app##__##_name,

#else

#define Z_REINS_PAGE_LISTENER_DEFINE(_app, _name)
#define Z_REINS_PAGE_LISTENER_INIT(_app, _name)

#endif /* CONFIG_REINS_WATCH */

/** @endcond */

/**
 * @brief Define a page
 *
 * The page can be in another file or module than its app. If the app is not
 * part of the image, the image does not link.
 *
 * @param _app        Name of the app, without quotes
 * @param _name       Name of the page, a C identifier without quotes
 * @param _title      Pointer to the title, see REINS_TEXT_DEFINE()
 * @param _state_type Type of the page state, or `struct reins_no_state`
 * @param ...         Callbacks and optional members, `.open` is mandatory
 */
#define REINS_PAGE_DEFINE(_app, _name, _title, _state_type, ...)                                   \
	BUILD_ASSERT(sizeof(_state_type) <= CONFIG_REINS_PAGE_POOL_SIZE,                           \
		     "State of page " #_app "/" #_name                                             \
		     " is larger than CONFIG_REINS_PAGE_POOL_SIZE");                               \
	BUILD_ASSERT(__alignof__(_state_type) <= REINS_PAGE_STATE_ALIGN,                           \
		     "State of page " #_app "/" #_name " needs a larger alignment");               \
	extern const Z_DECL_ALIGN(struct reins_app) _reins_app_##_app;                             \
	extern const Z_DECL_ALIGN(struct reins_page) _reins_page_##_app##__##_name;                \
	Z_REINS_PAGE_LISTENER_DEFINE(_app, _name)                                                  \
	const STRUCT_SECTION_ITERABLE(reins_page, _reins_page_##_app##__##_name) = {               \
		.app = &_reins_app_##_app,                                                         \
		.name = #_name,                                                                    \
		.title = _title,                                                                   \
		.state_size = sizeof(_state_type),                                                 \
		Z_REINS_PAGE_LISTENER_INIT(_app, _name) __VA_ARGS__}

#if defined(CONFIG_REINS_WATCH) || defined(__DOXYGEN__)

/**
 * @brief Let a page watch a zbus channel
 *
 * While the page is open, Reins calls its reins_page::update after each change. Use this
 * once for each channel. If the page or the channel is not part of the image, the image
 * does not link.
 *
 * Needs @kconfig{CONFIG_REINS_WATCH}.
 *
 * @param _app     Name of the app, without quotes
 * @param _page    Name of the page, without quotes
 * @param _channel Name of the channel, the first parameter of `ZBUS_CHAN_DEFINE()`
 */
#define REINS_PAGE_WATCH(_app, _page, _channel)                                                    \
	extern const Z_DECL_ALIGN(struct reins_page) _reins_page_##_app##__##_page;                \
	extern const Z_DECL_ALIGN(struct zbus_observer) _reins_page_listener_##_app##__##_page;    \
	extern const Z_DECL_ALIGN(struct zbus_channel) _channel;                                   \
	static atomic_t _reins_page_changed_##_app##__##_page##__##_channel;                       \
	const STRUCT_SECTION_ITERABLE(reins_page_watch,                                            \
				      _reins_page_watch_##_app##__##_page##__##_channel) = {       \
		.page = &_reins_page_##_app##__##_page,                                            \
		.channel = &_channel,                                                              \
		.changed = &_reins_page_changed_##_app##__##_page##__##_channel,                   \
	};                                                                                         \
	ZBUS_CHAN_ADD_OBS(_channel, _reins_page_listener_##_app##__##_page, 0)

#else

#define REINS_PAGE_WATCH(_app, _page, _channel)                                                    \
	BUILD_ASSERT(false, "REINS_PAGE_WATCH() needs CONFIG_REINS_WATCH")

#endif

/**
 * @brief Get the next page of an app, sorted by order and then by name
 *
 * @param app  App
 * @param prev Previous page, or NULL to get the first one
 *
 * @return The next page, or NULL after the last one
 */
const struct reins_page *reins_page_next(const struct reins_app *app,
					 const struct reins_page *prev);

/**
 * @brief Find a page by its name
 *
 * @param name Name such as `bake/main`, or `bake` for the default page
 *
 * @return The page, or NULL if it is not part of the image
 */
const struct reins_page *reins_page_find(const char *name);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_PAGE_H_ */
