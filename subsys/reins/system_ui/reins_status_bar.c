/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * What the status bar shows, and when. The backend draws it, and asks the items for
 * their texts each time.
 */

#include <stdbool.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/iterable_sections.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/page.h>
#include <bridle/reins/status_bar.h>
#include <bridle/reins/text.h>

#include "reins_internal.h"

/* Only used on the UI thread */
static struct reins_status status;
static bool visible;

/* Set by any thread, cleared by the UI thread */
static atomic_t requested;

static void show(void)
{
	/* A backend without a status bar does not have this function. */
	if (reins_backend.status_bar_show != NULL) {
		reins_backend.status_bar_show(visible ? &status : NULL);
	}
}

void reins_status_bar_show(const struct reins_page_context *ctx)
{
	visible = ctx != NULL && !ctx->page->hide_status_bar;
	if (visible) {
		status = (struct reins_status){
			.title = reins_text(ctx->page->title),
			/* There is nothing to go back to from the home page. */
			.control = ctx->depth > 0 ? reins_status_bar_control() : 0,
		};
	}
	show();
}

static void refresh_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	reins_ui_lock();
	/* Take the request first. One that comes while the items answer is not lost. */
	if (atomic_clear(&requested) != 0 && visible) {
		show();
	}
	reins_ui_unlock();
}

static K_WORK_DEFINE(refresh_work, refresh_handler);
static K_WORK_DELAYABLE_DEFINE(later_work, refresh_handler);

void reins_status_bar_wake(void)
{
	k_work_submit_to_queue(reins_backend.work_queue(), &refresh_work);
}

void reins_status_bar_refresh(void)
{
	/* Before that, there may be no UI thread. The first page asks the items anyway. */
	if (reins_core_is_on()) {
		atomic_set(&requested, 1);
		reins_status_bar_wake();
	}
}

void reins_status_bar_refresh_later(void)
{
	if (reins_core_is_on()) {
		atomic_set(&requested, 1);
		k_work_schedule_for_queue(reins_backend.work_queue(), &later_work,
					  REINS_BUSY_DELAY);
	}
}

#ifdef CONFIG_REINS_WATCH

/* The parameter is only there so that the image does not link if the item is missing. */
void reins_status_item_notify(const struct reins_status_item *item)
{
	ARG_UNUSED(item);

	reins_status_bar_refresh();
}

#endif /* CONFIG_REINS_WATCH */

/* Does a come before b? Ids are unique, so two items are never equal. */
static bool is_before(const struct reins_status_item *a, const struct reins_status_item *b)
{
	if (a->priority != b->priority) {
		return a->priority > b->priority;
	}

	return strcmp(a->id, b->id) < 0;
}

const struct reins_status_item *reins_status_item_next(const struct reins_status_item *prev)
{
	const struct reins_status_item *next = NULL;

	STRUCT_SECTION_FOREACH(reins_status_item, item) {
		if ((prev == NULL || is_before(prev, item)) &&
		    (next == NULL || is_before(item, next))) {
			next = item;
		}
	}

	return next;
}
