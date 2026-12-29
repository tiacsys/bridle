/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <bridle/telemetry/telemetry.h>

void telemetry_samples(const struct telemetry_group *group, uint64_t at, const void *samples,
		       size_t count)
{
	ARG_UNUSED(group);
	ARG_UNUSED(at);
	ARG_UNUSED(samples);
	ARG_UNUSED(count);
}

void telemetry_event(uint64_t at, const char *source, const char *kind,
		     struct telemetry_value value)
{
	ARG_UNUSED(at);
	ARG_UNUSED(source);
	ARG_UNUSED(kind);
	ARG_UNUSED(value);
}

void telemetry_state_set(const struct telemetry_state *state, uint64_t at,
			 struct telemetry_value value)
{
	ARG_UNUSED(state);
	ARG_UNUSED(at);
	ARG_UNUSED(value);
}

int telemetry_open(struct telemetry_reader *reader)
{
	ARG_UNUSED(reader);

	return -ENOSYS;
}

int telemetry_read(struct telemetry_reader *reader, uint8_t *buffer, size_t size,
		   k_timeout_t timeout)
{
	ARG_UNUSED(reader);
	ARG_UNUSED(buffer);
	ARG_UNUSED(size);
	ARG_UNUSED(timeout);

	return -ENOSYS;
}

void telemetry_close(struct telemetry_reader *reader)
{
	ARG_UNUSED(reader);
}
