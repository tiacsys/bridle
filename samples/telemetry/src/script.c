/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Runs a script again and again. Its events go to the telemetry without any code here. */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <bridle/script/script.h>

#define PERIOD   K_SECONDS(5)
#define PRIORITY 7

static void run_script(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		int rc = script_start(script_find("steps"));

		if (rc != 0) {
			printk("Cannot start the script: %d\n", rc);
		}
		k_sleep(PERIOD);
	}
}

K_THREAD_DEFINE(starter, 1024, run_script, NULL, NULL, NULL, PRIORITY, 0, 0);
