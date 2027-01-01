/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * A service that counts the baking time down. Like the heater, it does not know that there
 * is a display.
 *
 * The times are only used in the system work queue, so they need no lock. Other threads
 * only leave a request.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/zbus/zbus.h>

#include "baking.h"

LOG_MODULE_REGISTER(baking_service);

#define MINUTE K_SECONDS(CONFIG_BAKING_SECONDS_PER_MINUTE)

/* Copying a message takes much less than this. */
#define PUBLISH_TIMEOUT K_MSEC(50)

/* Nobody has asked for anything */
#define NO_REQUEST -1

ZBUS_CHAN_DEFINE(baking_channel, struct baking_status, NULL, NULL, ZBUS_OBSERVERS_EMPTY,
		 ZBUS_MSG_INIT(0));

/* The minutes that others want, 0 to stop */
static atomic_t wanted = ATOMIC_INIT(NO_REQUEST);

static struct baking_status baking;

static void publish_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(publish_work, publish_handler);

/* The end of the baking time must not get lost, so try again if the channel is in use. */
static void publish_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	if (zbus_chan_pub(&baking_channel, &baking, PUBLISH_TIMEOUT) != 0) {
		k_work_schedule(&publish_work, PUBLISH_TIMEOUT);
	}
}

static void minute_handler(struct k_work *work)
{
	if (baking.left == 0) {
		return;
	}

	baking.left--;
	baking.over = baking.left == 0;
	if (baking.over) {
		LOG_INF("The baking time is over");
	} else {
		k_work_schedule(k_work_delayable_from_work(work), MINUTE);
	}
	publish_handler(NULL);
}

static K_WORK_DELAYABLE_DEFINE(minute_work, minute_handler);

static void request_handler(struct k_work *work)
{
	int minutes = atomic_set(&wanted, NO_REQUEST);

	ARG_UNUSED(work);

	if (minutes == NO_REQUEST) {
		return;
	}

	if (minutes > 0) {
		LOG_INF("Baking for %d min", minutes);
		k_work_reschedule(&minute_work, MINUTE);
	} else {
		LOG_INF("Baking stopped");
		(void)k_work_cancel_delayable(&minute_work);
	}
	baking = (struct baking_status){.minutes = minutes, .left = minutes};
	publish_handler(NULL);
}

static K_WORK_DEFINE(request_work, request_handler);

void baking_start(int minutes)
{
	atomic_set(&wanted, MAX(minutes, 0));
	k_work_submit(&request_work);
}

void baking_stop(void)
{
	baking_start(0);
}
