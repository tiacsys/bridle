/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The messages of the telemetry service, see telemetry.cddl */

#ifndef BRIDLE_SUBSYS_TELEMETRY_TELEMETRY_MESSAGE_H_
#define BRIDLE_SUBSYS_TELEMETRY_TELEMETRY_MESSAGE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <bridle/telemetry/telemetry.h>

/* An event outside of the buffers. The texts have no zero at the end. */
struct telemetry_event_copy {
	uint64_t at;
	/* A text is in the array below, not in this value. */
	struct telemetry_value value;
	size_t source_length;
	size_t kind_length;
	size_t text_length;
	char source[CONFIG_TELEMETRY_NAME_SIZE];
	char kind[CONFIG_TELEMETRY_NAME_SIZE];
	char text[CONFIG_TELEMETRY_TEXT_SIZE];
};

/*
 * Get the current value of a state for the hello message. Return false if it needs more than
 * this number of bytes. Then the state is not in hello, and it follows as an event.
 */
typedef bool (*telemetry_get_state_t)(const struct telemetry_state *state, size_t space,
				      struct telemetry_event_copy *copy);

/* The largest number of bytes that an event needs in a message */
size_t telemetry_event_size(const struct telemetry_event_copy *event);

/*
 * The largest size of the hello message. Without the states, this is the size that it needs at
 * least.
 */
size_t telemetry_hello_size(bool with_states);

/* These functions return the size of the message, or -EMSGSIZE. */
int telemetry_encode_hello(uint8_t *buffer, size_t size, telemetry_get_state_t get_state,
			   struct telemetry_event_copy *copy);
int telemetry_encode_block(uint8_t *buffer, size_t size, const struct telemetry_group *group,
			   uint64_t at, const uint8_t *data, size_t length);
int telemetry_encode_event(uint8_t *buffer, size_t size, struct telemetry_event_copy *event);
/* The group is NULL for lost events. */
int telemetry_encode_lost(uint8_t *buffer, size_t size, const struct telemetry_group *group,
			  const struct telemetry_loss *lost);

#endif /* BRIDLE_SUBSYS_TELEMETRY_TELEMETRY_MESSAGE_H_ */
