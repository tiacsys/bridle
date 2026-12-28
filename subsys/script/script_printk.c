/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Shows the output and the end of scripts on the console. */

#include <zephyr/sys/printk.h>

#include <bridle/script/script.h>

static void output(const struct script *script, const char *line)
{
	printk("[%s] %s\n", script->name, line);
}

static void ended(const struct script_report *report)
{
	printk("script %s: %s%s%s\n", report->script->name, script_result_name(report->result),
	       report->message[0] != '\0' ? ": " : "", report->message);
}

SCRIPT_LISTENER_DEFINE(script_printk, output, ended);
