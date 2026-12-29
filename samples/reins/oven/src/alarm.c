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

/* Reins does not copy the text, so it only changes while no alarm is open. */
static char text[48];
static atomic_t open;
static atomic_t id;

/* [alarm] */
static void answered(int answer, void *user_data)
{
	atomic_clear(&open);
}

static void baking_changed(const struct zbus_channel *channel)
{
	const struct baking_status *status = zbus_chan_const_msg(channel);
	static struct reins_dialog alarm = {
		.kind = REINS_DIALOG_MESSAGE,
		.text = text,
		.answered = answered,
	};
	int ret;

	if (!status->over) {
		/* The cook has started again, so there is no reason for an alarm any more. */
		(void)reins_dialog_close(atomic_get(&id));
		return;
	}
	if (!atomic_cas(&open, 0, 1)) {
		return;
	}

	alarm.title = reins_text(&alarm_title);
	snprintk(text, sizeof(text), "The baking time of %d min is over.", status->minutes);
	/* Any thread can open a dialog of the system, and it never blocks. */
	ret = reins_dialog_open_system(&alarm, REINS_DIALOG_PRIORITY_HIGHEST);
	if (ret < 0) {
		LOG_ERR("No alarm (%d)", ret);
		atomic_clear(&open);
		return;
	}
	atomic_set(&id, ret);
}

ZBUS_LISTENER_DEFINE(oven_alarm, baking_changed);
ZBUS_CHAN_ADD_OBS(baking_channel, oven_alarm, 0);
/* [alarm] */
