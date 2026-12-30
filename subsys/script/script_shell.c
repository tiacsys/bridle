/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Shell commands of the script engine */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>

#include <bridle/script/fs.h>
#include <bridle/script/script.h>

#include "script_backend.h"
#include "script_log.h"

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

#ifdef CONFIG_SCRIPT_PARAMS
/* One command at a time uses this array, see set_shell(). */
static struct script_param values[CONFIG_SCRIPT_PARAMS_MAX];

/*
 * Read the arguments "name=value". The shell has removed the quotes, so the type of
 * a value comes from the declaration in the script. Returns the number of values.
 */
static int read_values(const struct shell *sh, size_t argc, char **argv)
{
	int rc;

	for (size_t i = 0; i < argc; i++) {
		char *equals = strchr(argv[i], '=');

		if (equals == NULL || equals == argv[i]) {
			shell_error(sh, "use name=value, not %s", argv[i]);
			return -EINVAL;
		}
		if (i < ARRAY_SIZE(values)) {
			*equals = '\0';
			values[i] = script_param_untyped(argv[i], equals + 1);
		}
	}

	rc = script_params_check(values, argc);
	if (rc == -E2BIG) {
		shell_error(sh, "a script has at most %d parameters", CONFIG_SCRIPT_PARAMS_MAX);
	} else if (rc == -ENAMETOOLONG) {
		shell_error(sh, "a name is longer than %d bytes", SCRIPT_PARAM_NAME_MAX);
	} else if (rc == -ENOSPC) {
		shell_error(sh, "the names and values need more than %d bytes",
			    CONFIG_SCRIPT_PARAMS_SIZE);
	}

	return rc == 0 ? (int)argc : rc;
}
#else
static const struct script_param *const values;

static int read_values(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(sh);
	ARG_UNUSED(argv);
	ARG_UNUSED(argc);

	/* The command takes no values then. */
	return 0;
}
#endif

#if !defined(CONFIG_SCRIPT_FS) || defined(CONFIG_SCRIPT_REPL)
static const struct script *find(const struct shell *sh, const char *name)
{
	const struct script *script = script_find(name);

	if (script == NULL) {
		shell_error(sh, "there is no script %s", name);
	}

	return script;
}
#endif

#ifdef CONFIG_SCRIPT_FS

static bool runs(const char *name, bool file)
{
	const struct script *running = script_running();

	return running != NULL && strcmp(running->name, name) == 0 &&
	       script_fs_is_file(running) == file;
}

static void show_file(const char *name, void *user_data)
{
	const struct shell *sh = user_data;

	shell_print(sh, "%s (file)%s", name, runs(name, true) ? " (running)" : "");
}

static void show_scripts(const struct shell *sh)
{
	STRUCT_SECTION_FOREACH(script, script) {
		shell_print(sh, "%s (firmware%s)%s", script->name,
			    script_fs_exists(script->name) ? ", hidden by a file" : "",
			    runs(script->name, false) ? " (running)" : "");
	}
	if (script_fs_foreach(show_file, (void *)sh) != 0) {
		shell_error(sh, "cannot read %s", CONFIG_SCRIPT_FS_PATH);
	}
}

/* Say why the file of a script cannot run. */
static void show_file_error(const struct shell *sh, const char *name, int rc)
{
	if (rc == -EFBIG) {
		shell_error(sh, "the file of %s is larger than %d bytes", name,
			    CONFIG_SCRIPT_FS_MAX_SIZE);
	} else if (rc == -ENODATA) {
		shell_error(sh, "the file of %s is empty", name);
	} else {
		shell_error(sh, "cannot read the file of %s (error %d)", name, rc);
	}
}

/*
 * Start the script of a file, or else the script of the firmware. A bad file or
 * file system never stops a script of the firmware.
 */
static int start_by_name(const struct shell *sh, const char *name, size_t count, uint32_t *number)
{
	const struct script *script = script_find(name);
	int rc = script_fs_start_params(name, values, count, number);

	if (rc != 0 && rc != -EBUSY) {
		if (rc != -ENOENT) {
			show_file_error(sh, name, rc);
		}
		if (script != NULL) {
			rc = script_start_params(script, values, count, number);
		} else if (rc == -ENOENT) {
			shell_error(sh, "there is no script %s", name);
		}
	}
	if (rc == -EBUSY) {
		shell_error(sh, "another script runs");
	}

	return rc;
}

static int cmd_start(const struct shell *sh, size_t argc, char **argv)
{
	int rc;

	if (!set_shell(sh, false)) {
		shell_error(sh, "another script runs");
		return -EBUSY;
	}
	rc = read_values(sh, argc - 2, &argv[2]);
	if (rc >= 0) {
		rc = start_by_name(sh, argv[1], rc, &output_run);
	}
	if (rc != 0) {
		atomic_ptr_clear(&output_shell);
	}

	return rc;
}

#else /* CONFIG_SCRIPT_FS */

static void show_scripts(const struct shell *sh)
{
	const struct script *running = script_running();

	STRUCT_SECTION_FOREACH(script, script) {
		shell_print(sh, "%s%s", script->name, script == running ? " (running)" : "");
	}
}

static int cmd_start(const struct shell *sh, size_t argc, char **argv)
{
	const struct script *script = find(sh, argv[1]);
	int rc;

	if (script == NULL) {
		return -ENOENT;
	}
	if (!set_shell(sh, false)) {
		shell_error(sh, "another script runs");
		return -EBUSY;
	}

	rc = read_values(sh, argc - 2, &argv[2]);
	if (rc >= 0) {
		rc = script_start_params(script, values, rc, &output_run);
		if (rc != 0) {
			shell_error(sh, "another script runs");
		}
	}
	if (rc != 0) {
		atomic_ptr_clear(&output_shell);
	}

	return rc;
}

#endif /* CONFIG_SCRIPT_FS */

static int cmd_list(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	show_scripts(sh);
	print_memory(sh);

	return 0;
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

			if (strands[i].line < 0) {
				shell_print(sh, "  line ?: %s%s", state, wait);
			} else if (strands[i].line == 0) {
				shell_print(sh, "  C function: %s%s", state, wait);
			} else {
				shell_print(sh, "  line %d: %s%s", strands[i].line, state, wait);
			}
		}
		shell_print(sh, "garbage collection: %u complete, longest pause %u us",
			    status.collections, status.longest_pause_us);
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
#ifdef CONFIG_SCRIPT_LOG
SHELL_SUBCMD_ADD((script), log, NULL, SHELL_HELP("Show the record of the runs", ""),
		 script_log_command, 1, 0);
#endif
#ifdef CONFIG_SCRIPT_PARAMS
SHELL_SUBCMD_ADD((script), start, &names,
		 SHELL_HELP("Start a script, with values for its parameters",
			    "<name> [<parameter>=<value> ...]"),
		 cmd_start, 2, SHELL_OPT_ARG_CHECK_SKIP);
#else
SHELL_SUBCMD_ADD((script), start, &names, SHELL_HELP("Start a script", "<name>"), cmd_start, 2, 0);
#endif
SHELL_SUBCMD_ADD((script), stop, NULL, SHELL_HELP("End the script and run its teardown()", ""),
		 cmd_stop, 1, 0);
SHELL_SUBCMD_ADD((script), abort, NULL, SHELL_HELP("End the script without its teardown()", ""),
		 cmd_abort, 1, 0);

SHELL_CMD_REGISTER(script, &script_cmds, "Run scripts", NULL);
