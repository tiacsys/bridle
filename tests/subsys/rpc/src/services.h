/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The groups that the tests call. The messages in messages.txt describe them too. */

#ifndef TESTS_SUBSYS_RPC_SERVICES_H_
#define TESTS_SUBSYS_RPC_SERVICES_H_

#include <stdint.h>

#include <zephyr/kernel.h>

#include <bridle/rpc/rpc.h>

/* What the methods did */
struct services {
	/* Number of runs of all methods */
	int runs;
	/* The thread of the last run */
	k_tid_t thread;
	/* heater */
	float target;
	bool on;
	/* script.start: the values as a text, for example "volume=5 label=test " */
	char values[128];
	uint32_t run;
	int stops;
	/* script.write */
	size_t written;
	/* The next heater.off gives this number back. */
	int off_result;
	/* The next heater.off calls this function, if there is one. */
	void (*off_hook)(void);
	/* The function for the limits of heater.set calls this one, if there is one. */
	void (*limits_hook)(void);
};

extern struct services services;

#endif /* TESTS_SUBSYS_RPC_SERVICES_H_ */
