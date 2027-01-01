/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * How a page learns that a zbus channel has changed.
 *
 * Two sides meet here. zbus calls the listener of a page in the context of the sender: any
 * thread or an interrupt, and the channel is still locked. The listener sets the mark of the
 * channel and submits a work item, and touches nothing else. The marks and the work item exist
 * all the time, so the listener does not have to know whether the page is still open.
 *
 * The UI thread does the rest. Opening, closing and updating all run there one after the
 * other, so a page cannot close during an update.
 *
 * Why no change is lost:
 * - The sender writes the value, then sets the mark, then submits the work item. The UI thread
 *   clears the mark first and reads the value after that. If the mark is set before it is
 *   cleared, the page reads the new value. If it is set after that, it stays set.
 * - A work item can be submitted again as soon as its handler starts. So after a mark was set,
 *   the handler always runs once more from its beginning.
 * - If the channel is locked, the page cannot read it, and the sender may already have called
 *   the listener. So the UI thread sets the mark again itself and tries later.
 *
 * Why no update comes after close:
 * - Switching off a listener does not wait for a sender that is already past the check of
 *   zbus. It can still set a mark after they were cleared. Therefore the handler only looks at
 *   the marks of the page that is visible. An old mark stays until its page opens again,
 *   which calls update for each channel anyway.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/zbus/zbus.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/page.h>

#include "reins_internal.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

/* Has the open page already reported an error? Only used on the UI thread. */
static bool error_logged;

static void update_handler(struct k_work *work);

/* Both run on the UI thread, so the handler never runs twice at the same time. */
static K_WORK_DEFINE(update_work, update_handler);
static K_WORK_DELAYABLE_DEFINE(retry_work, update_handler);

/*
 * The linker sorts the observers by the name of their channel, and zbus expects that those of
 * one channel are next to each other. This is not the case if a channel has observers from
 * both ZBUS_CHAN_DEFINE() and ZBUS_CHAN_ADD_OBS(), as with REINS_PAGE_WATCH(), and its name is
 * the beginning of another one, for example "temp" and "temperature". Then zbus forgets the
 * first observers without a word, and a service stops working because a page was added.
 */
int reins_watch_check(void)
{
	int index = 0;
	int lost = 0;

	STRUCT_SECTION_FOREACH(zbus_channel_observation, observation) {
		const struct zbus_channel_data *data = observation->chan->data;

		if (index < data->observers_start_idx || index >= data->observers_end_idx) {
			LOG_ERR("zbus never calls observer %p of channel %p, rename the channel",
				observation->obs, observation->chan);
			lost++;
		}
		index++;
	}

	return lost;
}

/*
 * Side of the sender
 */

void reins_watch_wake(void)
{
	k_work_submit_to_queue(reins_backend.work_queue(), &update_work);
}

void reins_page_notify(const struct reins_page *page, const struct zbus_channel *channel)
{
	STRUCT_SECTION_FOREACH(reins_page_watch, watch) {
		if (watch->page == page && watch->channel == channel) {
			atomic_set(watch->changed, 1);
		}
	}
	reins_watch_wake();
}

/*
 * Side of the UI thread
 */

static void update(struct reins_page_context *ctx, const struct reins_page_watch *watch)
{
	int ret;

	/* Clear the mark before the page reads the value, see above. */
	(void)atomic_clear(watch->changed);

	ret = ctx->page->update(ctx, watch->channel);
	if (ret == -EBUSY || ret == -EAGAIN) {
		atomic_set(watch->changed, 1);
		k_work_schedule_for_queue(reins_backend.work_queue(), &retry_work,
					  REINS_BUSY_DELAY);
	} else if (ret != 0 && !error_logged) {
		error_logged = true;
		LOG_ERR("Page %s/%s cannot show a new value (%d)", ctx->page->app->name,
			ctx->page->name, ret);
	}
}

static void update_changed(void)
{
	struct reins_page_context *ctx = reins_core_visible_context();

	if (ctx == NULL) {
		return;
	}

	STRUCT_SECTION_FOREACH(reins_page_watch, watch) {
		if (watch->page == ctx->page && atomic_get(watch->changed) != 0) {
			update(ctx, watch);
		}
	}
}

static void update_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	reins_ui_lock();
	update_changed();
	reins_ui_unlock();
}

void reins_watch_update_changed(void)
{
	update_changed();
}

void reins_watch_update_all(struct reins_page_context *ctx)
{
	STRUCT_SECTION_FOREACH(reins_page_watch, watch) {
		if (watch->page == ctx->page) {
			update(ctx, watch);
		}
	}
}

void reins_watch_start(const struct reins_page *page)
{
	error_logged = false;
	(void)zbus_obs_set_enable(page->listener, true);
}

void reins_watch_stop(const struct reins_page *page)
{
	(void)zbus_obs_set_enable(page->listener, false);
	STRUCT_SECTION_FOREACH(reins_page_watch, watch) {
		if (watch->page == page) {
			(void)atomic_clear(watch->changed);
		}
	}
}
