/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Shell commands of the script engine */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>

#include <bridle/script/script.h>

#ifdef CONFIG_SHELL_THREAD_PRIORITY_OVERRIDE
#define SHELL_PRIORITY CONFIG_SHELL_THREAD_PRIORITY
#else
#define SHELL_PRIORITY K_LOWEST_APPLICATION_THREAD_PRIO
#endif

/* A script can use all the time of its priority. The shell must stay usable. */
BUILD_ASSERT(SHELL_PRIORITY < CONFIG_SCRIPT_THREAD_PRIORITY,
	     "The shell needs a higher priority than the script engine");

/* The shell with the last command "script start" shows the output. */
static atomic_ptr_t output_shell;

static void output(const struct script *script, const char *line)
{
	const struct shell *sh = atomic_ptr_get(&output_shell);

	if (sh != NULL) {
		shell_print(sh, "[%s] %s", script->name, line);
	} else {
		printk("[%s] %s\n", script->name, line);
	}
}

static void ended(const struct script_report *report)
{
	const struct shell *sh = atomic_ptr_get(&output_shell);

	if (sh == NULL) {
		printk("script %s: %s\n", report->script->name, script_result_name(report->result));
		return;
	}

	if (report->message[0] != '\0') {
		shell_error(sh, "%s", report->message);
	}
	shell_print(sh, "script %s: %s after %u ms, highest memory use %zu bytes",
		    report->script->name, script_result_name(report->result), report->duration_ms,
		    report->heap.peak);
}

SCRIPT_LISTENER_DEFINE(script_shell, output, ended);

static int cmd_list(const struct shell *sh, size_t argc, char **argv)
{
	const struct script *running = script_running();
	struct script_heap heap;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	STRUCT_SECTION_FOREACH(script, script) {
		shell_print(sh, "%s%s", script->name, script == running ? " (running)" : "");
	}

	script_heap_get(&heap);
	shell_print(sh, "memory: %zu of %zu bytes used, highest use %zu bytes", heap.used,
		    heap.size, heap.peak);

	return 0;
}

static int cmd_start(const struct shell *sh, size_t argc, char **argv)
{
	const struct script *script = script_find(argv[1]);
	void *previous = atomic_ptr_get(&output_shell);
	int rc;

	ARG_UNUSED(argc);

	if (script == NULL) {
		shell_error(sh, "there is no script %s", argv[1]);
		return -ENOENT;
	}

	/* The script can end before script_start() returns. */
	if (script_running() == NULL) {
		atomic_ptr_set(&output_shell, (void *)sh);
	}
	rc = script_start(script);
	if (rc != 0) {
		atomic_ptr_set(&output_shell, previous);
		shell_error(sh, "another script runs");
	}

	return rc;
}

static int request(const struct shell *sh, int rc)
{
	if (rc != 0) {
		shell_error(sh, "no script runs");
	}

	return rc;
}

static int cmd_stop(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return request(sh, script_stop());
}

static int cmd_abort(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return request(sh, script_abort());
}

static void get_name(size_t idx, struct shell_static_entry *entry)
{
	size_t count;

	STRUCT_SECTION_COUNT(script, &count);
	entry->syntax = NULL;
	entry->handler = NULL;
	entry->subcmd = NULL;
	entry->help = NULL;

	if (idx < count) {
		const struct script *script;

		STRUCT_SECTION_GET(script, idx, &script);
		entry->syntax = script->name;
	}
}

SHELL_DYNAMIC_CMD_CREATE(names, get_name);

SHELL_STATIC_SUBCMD_SET_CREATE(
	script_cmds,
	SHELL_CMD_ARG(list, NULL, SHELL_HELP("Show all scripts and the memory use", ""), cmd_list,
		      1, 0),
	SHELL_CMD_ARG(start, &names, SHELL_HELP("Start a script", "<name>"), cmd_start, 2, 0),
	SHELL_CMD_ARG(stop, NULL, SHELL_HELP("End the script and run its teardown()", ""), cmd_stop,
		      1, 0),
	SHELL_CMD_ARG(abort, NULL, SHELL_HELP("End the script without its teardown()", ""),
		      cmd_abort, 1, 0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(script, &script_cmds, "Run scripts", NULL);
