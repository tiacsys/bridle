/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Calls the functions of the polled groups on one time grid.
 *
 * A step of the grid is one period of the highest rate. A group is due at each step that is a
 * multiple of its own number of steps. One delayable work item waits for the next step at
 * which a group is due.
 *
 * Nobody cancels this work item. A cancel while it runs would refuse the schedule of a new
 * reader. After the close of a reader, the item can run one more time. Then it finds no
 * reader, and does not schedule itself again. A new reader schedules it at once.
 */

#include <zephyr/kernel.h>

#include <bridle/telemetry/telemetry.h>

#include "telemetry_poll.h"

#define STEP_US (USEC_PER_SEC / CONFIG_TELEMETRY_RATE_MAX_HZ)

BUILD_ASSERT(USEC_PER_SEC % CONFIG_TELEMETRY_RATE_MAX_HZ == 0,
	     "CONFIG_TELEMETRY_RATE_MAX_HZ must divide 1000000");

/* The work queue of the functions. Only this line selects it. */
#define POLL_QUEUE (&k_sys_work_q)

static void poll_groups(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(poll_work, poll_groups);

static void poll_groups(struct k_work *work)
{
	uint32_t session = telemetry_reader_session();
	uint64_t now = telemetry_now() / STEP_US;
	uint64_t next = UINT64_MAX;

	ARG_UNUSED(work);

	if (session == 0) {
		return;
	}

	STRUCT_SECTION_FOREACH(telemetry_poll, poll) {
		struct telemetry_poll_data *data = poll->data;
		/* The last step of this group. A late run takes only this one. */
		uint64_t step = now - now % poll->steps;

		if (data->session != session) {
			/* A new reader starts with the next step. */
			data->session = session;
			data->first = true;
			data->next = step + poll->steps;
		} else if (data->next <= now) {
			data->next = step + poll->steps;
			/* The function before can take long. */
			if (telemetry_reader_session() != session) {
				return;
			}
			if (poll->function(poll->values, data->first) == 0) {
				telemetry_session_samples(session, poll->group, step * STEP_US,
							  poll->values);
			}
			data->first = false;
		}
		next = MIN(next, data->next);
	}

	/* The first tick that is not before the step */
	telemetry_session_schedule(session, POLL_QUEUE, &poll_work,
				   K_TIMEOUT_ABS_TICKS(k_us_to_ticks_ceil64(next * STEP_US)));
}

void telemetry_poll_start(void)
{
	size_t count;

	STRUCT_SECTION_COUNT(telemetry_poll, &count);
	if (count > 0) {
		int rc = k_work_reschedule_for_queue(POLL_QUEUE, &poll_work, K_NO_WAIT);

		/*
		 * It fails if the queue does not run yet (-ENODEV), or while someone drains it
		 * or has it plugged (-EBUSY).
		 */
		__ASSERT(rc >= 0, "Cannot submit the polled groups: %d", rc);
		ARG_UNUSED(rc);
	}
}
