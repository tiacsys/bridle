/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include "pump.h"

static atomic_t moving;
static void (*changed)(void);

static void end_movement(struct k_work *work)
{
	ARG_UNUSED(work);

	/* First the new state, then the message about it */
	atomic_clear(&moving);
	if (changed != NULL) {
		changed();
	}
}

static K_WORK_DELAYABLE_DEFINE(movement, end_movement);

int pump_move(int volume)
{
	if (volume < 1 || volume > PUMP_VOLUME_MAX) {
		return -EINVAL;
	}
	if (atomic_set(&moving, 1) != 0) {
		return -EBUSY;
	}
	k_work_schedule(&movement, K_MSEC(100 * volume));

	return 0;
}

void pump_stop(void)
{
	k_work_cancel_delayable(&movement);
	end_movement(NULL);
}

bool pump_finished(void)
{
	return atomic_get(&moving) == 0;
}

void pump_set_listener(void (*listener)(void))
{
	changed = listener;
}
