/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Shell commands of the script engine */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <bridle/script/script.h>

#include "script_backend.h"

#ifdef CONFIG_SHELL_THREAD_PRIORITY_OVERRIDE
#define SHELL_PRIORITY CONFIG_SHELL_THREAD_PRIORITY
#else
#define SHELL_PRIORITY K_LOWEST_APPLICATION_THREAD_PRIO
#endif

/* A script can use all the time of its priority. The shell must stay usable. */
BUILD_ASSERT(SHELL_PRIORITY < CONFIG_SCRIPT_THREAD_PRIORITY,
	     "The shell needs a higher priority than the script engine");

/*
 * The shell that started a script, and the number of this run. The shell stays here until
 * the script ended. It shows no other runs, for example of scripts that the firmware starts.
 */
static atomic_ptr_t output_shell;
static uint32_t output_run;

static const struct shell *get_shell(void)
{
	return script_run_number() == output_run ? atomic_ptr_get(&output_shell) : NULL;
}

/* The script is a prompt. */
static bool prompt;

/* Only one shell can start a script at a time. Set the shell first: the script can end soon. */
static bool set_shell(const struct shell *sh, bool is_prompt)
{
	if (!atomic_ptr_cas(&output_shell, NULL, (void *)sh)) {
		return false;
	}
	prompt = is_prompt;

	return true;
}

static void output(const struct script *script, const char *line)
{
	const struct shell *sh = get_shell();

	if (sh == NULL) {
		return;
	}

	if (prompt) {
		shell_print(sh, "%s", line);
	} else {
		shell_print(sh, "[%s] %s", script->name, line);
	}
}

static void ended(const struct script_report *report)
{
	const struct shell *sh = get_shell();

	if (sh == NULL) {
		return;
	}

	if (prompt) {
		shell_set_bypass(sh, NULL, NULL);
	}
	/* After the report, the user or a program can start the next script at once. */
	atomic_ptr_clear(&output_shell);
	if (report->message[0] != '\0') {
		shell_error(sh, "%s", report->message);
	}
	shell_print(sh, "script %s: %s after %u ms, highest memory use %zu bytes",
		    report->script->name, script_result_name(report->result), report->duration_ms,
		    report->heap.peak);
}

SCRIPT_LISTENER_DEFINE(script_shell, output, ended);

static void print_memory(const struct shell *sh)
{
	struct script_heap heap;

	script_heap_get(&heap);
	shell_print(sh, "memory: %zu of %zu bytes used, highest use %zu bytes", heap.used,
		    heap.size, heap.peak);
}

static int cmd_list(const struct shell *sh, size_t argc, char **argv)
{
	const struct script *running = script_running();

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	STRUCT_SECTION_FOREACH(script, script) {
		shell_print(sh, "%s%s", script->name, script == running ? " (running)" : "");
	}

	print_memory(sh);

	return 0;
}

static const struct script *find(const struct shell *sh, const char *name)
{
	const struct script *script = script_find(name);

	if (script == NULL) {
		shell_error(sh, "there is no script %s", name);
	}

	return script;
}

static int cmd_start(const struct shell *sh, size_t argc, char **argv)
{
	const struct script *script = find(sh, argv[1]);
	int rc = -EBUSY;

	ARG_UNUSED(argc);

	if (script == NULL) {
		return -ENOENT;
	}

	if (set_shell(sh, false)) {
		rc = script_start_run(script, &output_run);
		if (rc != 0) {
			atomic_ptr_clear(&output_shell);
		}
	}
	if (rc != 0) {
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

#ifdef CONFIG_SCRIPT_REPL
static void write_console(const char *text)
{
	const struct shell *sh = atomic_ptr_get(&output_shell);

	if (sh != NULL) {
		shell_fprintf(sh, SHELL_NORMAL, "%s", text);
	}
}

/* During the prompt, the shell gives all bytes to this function. */
static void receive(const struct shell *sh, uint8_t *data, size_t size, void *user_data)
{
	ARG_UNUSED(sh);
	ARG_UNUSED(user_data);

	script_repl_input(data, size);
}

static int cmd_repl(const struct shell *sh, size_t argc, char **argv)
{
	const struct script *script = NULL;
	int rc = -EBUSY;

	if (argc > 1) {
		script = find(sh, argv[1]);
		if (script == NULL) {
			return -ENOENT;
		}
	}

	if (set_shell(sh, true)) {
		shell_set_bypass(sh, receive, NULL);
		rc = script_repl_start_run(script, write_console, &output_run);
		if (rc != 0) {
			shell_set_bypass(sh, NULL, NULL);
			atomic_ptr_clear(&output_shell);
		}
	}
	if (rc != 0) {
		shell_error(sh, "another script runs");
	}

	return rc;
}
#endif

#ifdef CONFIG_SCRIPT_STATUS
static int cmd_status(const struct shell *sh, size_t argc, char **argv)
{
	struct script_strand strands[CONFIG_SCRIPT_STATUS_STRANDS];
	struct script_status status;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	if (script_status_get(&status, strands, ARRAY_SIZE(strands)) != 0) {
		shell_print(sh, "no script runs");
	} else {
		shell_print(sh, "script %s: %s%s", status.name, script_phase_name(status.phase),
			    status.ending ? ", must end" : "");
		for (size_t i = 0; i < status.strand_count; i++) {
			const char *state = strands[i].wait != NULL ? "waits in " : "calculates";
			const char *wait = strands[i].wait != NULL ? strands[i].wait : "";

			if (strands[i].line == 0) {
				shell_print(sh, "  C function: %s%s", state, wait);
			} else {
				shell_print(sh, "  line %d: %s%s", strands[i].line, state, wait);
			}
		}
	}
	print_memory(sh);

	return 0;
}

SHELL_SUBCMD_ADD((script), status, NULL,
		 SHELL_HELP("Show the lines of the running script and the memory use", ""),
		 cmd_status, 1, 0);
#endif

#ifdef CONFIG_SCRIPT_TRACE
static int cmd_trace(const struct shell *sh, size_t argc, char **argv)
{
	bool on = strcmp(argv[1], "on") == 0;

	ARG_UNUSED(argc);

	if (!on && strcmp(argv[1], "off") != 0) {
		shell_error(sh, "use on or off");
		return -EINVAL;
	}
	script_trace_set(on);

	return 0;
}

SHELL_SUBCMD_ADD((script), trace, NULL, SHELL_HELP("Print each line as it runs", "(on|off)"),
		 cmd_trace, 2, 0);
#endif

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

#ifdef CONFIG_SCRIPT_REPL
SHELL_SUBCMD_ADD((script), repl, &names,
		 SHELL_HELP("Type Lua on the device, Ctrl+D ends it.\n"
			    "With a name, first load this script. Its lines outside of\n"
			    "functions run at once.",
			    "[<name>]"),
		 cmd_repl, 1, 1);
#endif

SHELL_SUBCMD_SET_CREATE(script_cmds, (script));

SHELL_SUBCMD_ADD((script), list, NULL, SHELL_HELP("Show all scripts and the memory use", ""),
		 cmd_list, 1, 0);
SHELL_SUBCMD_ADD((script), start, &names, SHELL_HELP("Start a script", "<name>"), cmd_start, 2, 0);
SHELL_SUBCMD_ADD((script), stop, NULL, SHELL_HELP("End the script and run its teardown()", ""),
		 cmd_stop, 1, 0);
SHELL_SUBCMD_ADD((script), abort, NULL, SHELL_HELP("End the script without its teardown()", ""),
		 cmd_abort, 1, 0);

SHELL_CMD_REGISTER(script, &script_cmds, "Run scripts", NULL);
