/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Tells the cook that the baking time is over, on whatever page they are.
 *
 * This is the bridge between a service and Reins. The service only publishes its status, and
 * does not know Reins. No page can do this, because a page only exists while it is visible.
 * So it is a part of the product of its own: a listener on the channel that opens a dialog of
 * the system.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>
#include <zephyr/zbus/zbus.h>

#include <bridle/reins/reins.h>

#include "baking.h"

LOG_MODULE_REGISTER(oven_alarm, CONFIG_OVEN_LOG_LEVEL);

REINS_TEXT_DEFINE(alarm_title, "Oven");
REINS_TEXT_DEFINE(alarm_over, "The baking time of %d min is over.");

/* Reins does not copy the text, so it only changes while no alarm is open. */
static char text[48];
static atomic_t open;
static atomic_t id;
static int minutes;
/* The alarm has closed to open again in the new language */
static atomic_t again;

static void show_alarm(void);

/* [alarm] */
static void answered(int answer, void *user_data)
{
	if (atomic_clear(&again) != 0) {
		show_alarm();
	} else {
		atomic_clear(&open);
	}
}

static void show_alarm(void)
{
	static struct reins_dialog alarm = {
		.kind = REINS_DIALOG_MESSAGE,
		.title_id = &alarm_title,
		.text = text,
		.answered = answered,
	};
	int ret;

	snprintk(text, sizeof(text), reins_text(&alarm_over), minutes);
	/* Any thread can open a dialog of the system, and it never blocks. */
	ret = reins_dialog_open_system(&alarm, REINS_DIALOG_PRIORITY_HIGHEST);
	if (ret < 0) {
		LOG_ERR("No alarm (%d)", ret);
		atomic_clear(&open);
		return;
	}
	atomic_set(&id, ret);
}

static void baking_changed(const struct zbus_channel *channel)
{
	const struct baking_status *status = zbus_chan_const_msg(channel);

	if (!status->over) {
		/* The cook has started again, so there is no reason for an alarm any more. */
		atomic_clear(&again);
		(void)reins_dialog_close(atomic_get(&id));
		return;
	}
	if (!atomic_cas(&open, 0, 1)) {
		return;
	}

	minutes = status->minutes;
	show_alarm();
}

ZBUS_LISTENER_DEFINE(oven_alarm, baking_changed);
ZBUS_CHAN_ADD_OBS(baking_channel, oven_alarm, 0);
/* [alarm] */

#ifdef CONFIG_REINS_SETTINGS

/*
 * The title follows the language by itself. The message has a number, so the alarm formats it
 * itself. It may not change the text of an open dialog, so it closes the alarm and opens it
 * again. This listener and the callback of the dialog both run on the UI thread.
 */
static void language_changed(const struct zbus_channel *channel)
{
	if (atomic_get(&open) != 0 && reins_dialog_close(atomic_get(&id)) == 0) {
		atomic_set(&again, 1);
	}
}

ZBUS_LISTENER_DEFINE(oven_alarm_language, language_changed);
ZBUS_CHAN_ADD_OBS(reins_language_chan, oven_alarm_language, 0);

#endif /* CONFIG_REINS_SETTINGS */
