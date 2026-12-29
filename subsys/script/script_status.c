/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The engine writes a copy of its state here, and other threads read only this copy.
 * Thus they never touch the memory of a script.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>

#include <bridle/script/script.h>

#include "script_backend.h"

struct entry {
	bool used;
	struct script_strand strand;
};

static enum script_phase phase;
static uint32_t collections;
static uint32_t longest_pause_us;
static struct entry entries[CONFIG_SCRIPT_STATUS_STRANDS];

void script_status_reset(void)
{
	phase = SCRIPT_PHASE_LOAD;
	collections = 0;
	longest_pause_us = 0;
}

void script_status_phase(enum script_phase new_phase)
{
	K_SPINLOCK(&script_lock) {
		phase = new_phase;
	}
}

void script_status_set(size_t index, int line, const char *wait)
{
	K_SPINLOCK(&script_lock) {
		entries[index].used = true;
		entries[index].strand.wait = wait;
		/* 0 is a C function, and the last line of the script stays. */
		if (line != 0) {
			entries[index].strand.line = line;
		}
	}
}

void script_status_clear(size_t index)
{
	K_SPINLOCK(&script_lock) {
		entries[index] = (struct entry){0};
	}
}

void script_status_collection(uint32_t pause_us, bool complete)
{
	K_SPINLOCK(&script_lock) {
		longest_pause_us = MAX(longest_pause_us, pause_us);
		if (complete) {
			collections++;
		}
	}
}

int script_status_get(struct script_status *status, struct script_strand *strands, size_t size)
{
	int rc = -ESRCH;

	memset(status, 0, sizeof(*status));

	/*
	 * The engine removes all strands before the script ends. Thus the strands belong
	 * to the script with this name.
	 */
	K_SPINLOCK(&script_lock) {
		status->phase = phase;
		status->collections = collections;
		status->longest_pause_us = longest_pause_us;
		if (script_status_core(status)) {
			rc = 0;
			ARRAY_FOR_EACH_PTR(entries, entry) {
				if (!entry->used) {
					continue;
				}
				if (status->strand_count < size) {
					strands[status->strand_count] = entry->strand;
				}
				status->strand_count++;
			}
		}
	}

	return rc;
}
