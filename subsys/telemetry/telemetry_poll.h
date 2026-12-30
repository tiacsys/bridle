/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_TELEMETRY_TELEMETRY_POLL_H_
#define BRIDLE_SUBSYS_TELEMETRY_TELEMETRY_POLL_H_

#include <bridle/telemetry/telemetry.h>

/* For a new reader. telemetry.c calls this with its lock, thus it never waits. */
void telemetry_poll_start(void);

/* telemetry.c implements these functions for the polled groups. */

/* The number of the open reader, or 0 */
uint32_t telemetry_reader_session(void);

/* Like telemetry_samples() with one sample, but only for this reader. */
void telemetry_session_samples(uint32_t session, const struct telemetry_group *group, uint64_t at,
			       const void *sample);

/* Schedule the work, if this reader is still open. */
void telemetry_session_schedule(uint32_t session, struct k_work_q *queue,
				struct k_work_delayable *work, k_timeout_t timeout);

#endif /* BRIDLE_SUBSYS_TELEMETRY_TELEMETRY_POLL_H_ */
