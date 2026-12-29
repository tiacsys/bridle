/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A simple transport: each message is a line with hexadecimal digits on the console. */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <bridle/telemetry/telemetry.h>

#define PRIORITY 7

static void send_messages(void *p1, void *p2, void *p3)
{
	static uint8_t message[CONFIG_TELEMETRY_MESSAGE_SIZE];
	struct telemetry_reader reader;
	int size;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	size = telemetry_open(&reader);
	if (size < 0) {
		printk("There is another reader: %d\n", size);
		return;
	}

	while (true) {
		size = telemetry_read(&reader, message, sizeof(message), K_FOREVER);
		if (size < 0) {
			printk("Cannot read a message: %d\n", size);
			break;
		}
		printk("telemetry: ");
		for (int i = 0; i < size; i++) {
			printk("%02x", message[i]);
		}
		printk("\n");
	}

	telemetry_close(&reader);
}

K_THREAD_DEFINE(console, 2048, send_messages, NULL, NULL, NULL, PRIORITY, 0, 0);
