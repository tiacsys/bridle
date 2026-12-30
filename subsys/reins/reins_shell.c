/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Shell commands that operate the GUI with actions, and tell what is on the display.
 * They are made for test programs: each command answers with exactly one line, which
 * starts with "@reins " and continues with JSON.
 *
 * A command answers when its effect is visible. For that it asks again and again on
 * the UI thread, until no page change is waiting and nothing moves any more. So a
 * test never has to guess how long something takes.
 *
 * The thread of the shell waits for the UI thread, and the UI thread can wait for the lock of
 * the toolkit. So the caller of a command must not hold this lock.
 */

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>
#include <bridle/reins/language.h>
#include <bridle/reins/navigation.h>
#include <bridle/reins/page.h>
#include <bridle/reins/text.h>

#include "reins_internal.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

#define PREFIX "@reins "

/* How long to wait before looking again */
#define POLL_INTERVAL K_MSEC(5)

/* A command that is running. The shell waits while the UI thread works on it. */
struct job {
	struct k_work work;
	const struct shell *sh;

	/* What the command is about: the name of an action, a page or a file */
	const char *name;

	/*
	 * Optional, runs once before the answer. It returns NULL on success, or the
	 * reason why the command is not possible.
	 */
	const char *(*prepare)(struct job *job);
	/* Optional, adds something to a successful answer */
	void (*extend)(struct job *job);

	reins_action_t action;
	/* Of a series of screenshots */
	uint32_t count;
	uint32_t interval;
	bool last_try;
	bool answered;
	int ret;
};

static void run_on_ui_thread(struct job *job, k_work_handler_t handler)
{
	struct k_work_sync sync;

	k_work_init(&job->work, handler);
	k_work_submit_to_queue(reins_backend.work_queue(), &job->work);
	k_work_flush(&job->work, &sync);
}

/*
 * Answers
 */

static void print_string(const struct shell *sh, const char *string)
{
	shell_fprintf_normal(sh, "\"");
	while (*string != '\0') {
		size_t plain = 0;

		while ((uint8_t)string[plain] >= ' ' && string[plain] != '"' &&
		       string[plain] != '\\') {
			plain++;
		}
		if (plain > 0) {
			shell_fprintf_normal(sh, "%.*s", (int)plain, string);
			string += plain;
			continue;
		}

		shell_fprintf_normal(sh, "\\u%04x", (uint8_t)*string);
		string++;
	}
	shell_fprintf_normal(sh, "\"");
}

static int fail(const struct shell *sh, int ret, const char *reason, const char *name)
{
	shell_fprintf_normal(sh, PREFIX "{\"ok\":false,\"error\":\"%s\",\"name\":", reason);
	print_string(sh, name);
	shell_fprintf_normal(sh, "}\n");
	reins_shell_time_stop();

	return ret;
}

static void try_to_answer(struct job *job)
{
	bool settled =
		reins_core_is_idle() && (reins_backend.settle == NULL || reins_backend.settle());
	const struct reins_page *page = reins_core_visible();
	const char *reason = NULL;

	if (!settled && !job->last_try) {
		return;
	}
	job->answered = true;

	if (page == NULL) {
		job->ret = fail(job->sh, -ENODEV, "No page is open", CONFIG_REINS_HOME);
		return;
	}

	if (job->prepare != NULL) {
		reason = job->prepare(job);
	}
	if (reason != NULL) {
		job->ret = fail(job->sh, -EIO, reason, job->name);
		return;
	}

	shell_fprintf_normal(job->sh, PREFIX "{\"ok\":true,\"page\":\"%s/%s\",\"settled\":%s",
			     page->app->name, page->name, settled ? "true" : "false");
	if (job->extend != NULL) {
		job->extend(job);
	}
	shell_fprintf_normal(job->sh, "}\n");
	reins_shell_time_stop();
}

static void answer_handler(struct k_work *work)
{
	reins_ui_lock();
	try_to_answer(CONTAINER_OF(work, struct job, work));
	reins_ui_unlock();
}

/* Run the handler again and again until it has answered. It must do so at the last try. */
static int repeat(struct job *job, k_work_handler_t handler)
{
	k_timepoint_t end = sys_timepoint_calc(K_MSEC(CONFIG_REINS_SHELL_TIMEOUT));

	job->answered = false;
	while (true) {
		job->last_try = sys_timepoint_expired(end);
		run_on_ui_thread(job, handler);
		if (job->answered) {
			return job->ret;
		}
		k_sleep(POLL_INTERVAL);
	}
}

static int answer(struct job *job)
{
	return repeat(job, answer_handler);
}

static int check_on(const struct shell *sh)
{
	return reins_core_is_on() ? 0 : fail(sh, -ENODEV, "Reins is off", CONFIG_REINS_HOME);
}

/*
 * Commands
 */

struct element_list {
	const struct shell *sh;
	bool started;
};

static void print_element(const struct reins_element *element, void *user_data)
{
	static const char *const kinds[] = {
		[REINS_ELEMENT_TEXT] = "text",     [REINS_ELEMENT_BUTTON] = "button",
		[REINS_ELEMENT_VALUE] = "value",   [REINS_ELEMENT_SWITCH] = "switch",
		[REINS_ELEMENT_CHOICE] = "choice", [REINS_ELEMENT_OTHER] = "other",
	};
	struct element_list *list = user_data;
	const struct shell *sh = list->sh;

	shell_fprintf_normal(sh, "%s{\"kind\":\"%s\"", list->started ? "," : "",
			     kinds[element->kind]);
	list->started = true;
	if (element->id != NULL) {
		shell_fprintf_normal(sh, ",\"id\":");
		print_string(sh, element->id);
	}
	if (element->text != NULL) {
		shell_fprintf_normal(sh, ",\"text\":");
		print_string(sh, element->text);
	}
	if (element->detail != NULL) {
		shell_fprintf_normal(sh, ",\"detail\":");
		print_string(sh, element->detail);
	}
	if (element->kind == REINS_ELEMENT_VALUE || element->kind == REINS_ELEMENT_SWITCH) {
		shell_fprintf_normal(sh, ",\"value\":%d", element->value);
	}
	shell_fprintf_normal(sh, "%s%s%s}", element->usable ? ",\"usable\":true" : "",
			     element->focused ? ",\"focused\":true" : "",
			     element->editing ? ",\"editing\":true" : "");
}

/* Which dialog is visible. Then the elements are those of the dialog. */
static void add_dialog(struct job *job)
{
#ifdef CONFIG_REINS_DIALOG
	static const char *const kinds[] = {
		[REINS_DIALOG_MESSAGE] = "message",
		[REINS_DIALOG_CONFIRM] = "confirm",
		[REINS_DIALOG_CHOICE] = "choice",
	};
	bool system;
	const struct reins_dialog *dialog = reins_dialog_visible(&system);

	if (dialog != NULL) {
		shell_fprintf_normal(job->sh, ",\"dialog\":{\"kind\":\"%s\",\"system\":%s}",
				     kinds[dialog->kind], system ? "true" : "false");
	}
#else
	ARG_UNUSED(job);
#endif
}

static void add_elements(struct job *job)
{
	struct element_list list = {.sh = job->sh};

	add_dialog(job);

	shell_fprintf_normal(job->sh, ",\"elements\":[");
	if (reins_backend.describe != NULL) {
		reins_backend.describe(print_element, &list);
	}
	shell_fprintf_normal(job->sh, "]");
}

static int cmd_screen(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .extend = add_elements};
	int ret = check_on(sh);

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return ret != 0 ? ret : answer(&job);
}

static void print_finding(const struct reins_fit_finding *finding, void *user_data)
{
	static const char *const problems[] = {
		[REINS_FIT_CUT] = "cut",
		[REINS_FIT_SHORTENED] = "shortened",
		[REINS_FIT_COVERED] = "covered",
	};
	struct element_list *list = user_data;
	const struct shell *sh = list->sh;

	shell_fprintf_normal(sh, "%s{\"problem\":\"%s\",\"text\":", list->started ? "," : "",
			     problems[finding->problem]);
	list->started = true;
	print_string(sh, finding->text);
	if (finding->id != NULL) {
		shell_fprintf_normal(sh, ",\"id\":");
		print_string(sh, finding->id);
	}
	shell_fprintf_normal(sh, "}");
}

static void add_languages(struct job *job)
{
	const struct reins_language *language = NULL;
	const char *separator = "";

	shell_fprintf_normal(job->sh, ",\"language\":");
	print_string(job->sh, reins_language_get()->code);
	shell_fprintf_normal(job->sh, ",\"languages\":[");
	while ((language = reins_language_next(language)) != NULL) {
		shell_fprintf_normal(job->sh, "%s{\"code\":", separator);
		print_string(job->sh, language->code);
		shell_fprintf_normal(job->sh, ",\"name\":");
		print_string(job->sh, language->name);
		shell_fprintf_normal(job->sh, "}");
		separator = ",";
	}
	shell_fprintf_normal(job->sh, "]");
}

/* The findings, and what they depend on: the language and the size of the display */
static void add_findings(struct job *job)
{
	struct element_list list = {.sh = job->sh};

	add_dialog(job);
	add_languages(job);
#if defined(CONFIG_DISPLAY) && DT_HAS_CHOSEN(zephyr_display)
	struct display_capabilities capabilities;

	display_get_capabilities(DEVICE_DT_GET(DT_CHOSEN(zephyr_display)), &capabilities);
	shell_fprintf_normal(job->sh, ",\"width\":%u,\"height\":%u", capabilities.x_resolution,
			     capabilities.y_resolution);
#endif
	shell_fprintf_normal(job->sh, ",\"findings\":[");
	reins_backend.check_fit(print_finding, &list);
	shell_fprintf_normal(job->sh, "]");
}

static int cmd_fit(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .extend = add_findings};
	int ret = check_on(sh);

	ARG_UNUSED(argc);

	if (ret != 0) {
		return ret;
	}
	if (reins_backend.check_fit == NULL) {
		/* A program can recognize this by "supported", and go on without the check. */
		shell_fprintf_normal(sh,
				     PREFIX "{\"ok\":false,\"supported\":false,\"error\":\"The "
					    "backend cannot check this\",\"name\":\"%s\"}\n",
				     argv[0]);
		reins_shell_time_stop();
		return -ENOTSUP;
	}

	return answer(&job);
}

static int cmd_open(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh};
	int ret = check_on(sh);

	ARG_UNUSED(argc);

	if (ret != 0) {
		return ret;
	}

	ret = reins_open(argv[1], NULL, 0);
	if (ret != 0) {
		return fail(sh, ret, "Page does not exist", argv[1]);
	}

	return answer(&job);
}

/* Like the action of a key, it waits for the new page if the page is about to change. */
static void try_to_trigger(struct job *job)
{
	if (reins_core_is_idle()) {
		job->answered = true;
		reins_core_trigger(job->action);
	} else if (job->last_try) {
		job->answered = true;
		job->ret = fail(job->sh, -EBUSY, "The page change takes too long", job->name);
	}
}

static void action_handler(struct k_work *work)
{
	reins_ui_lock();
	try_to_trigger(CONTAINER_OF(work, struct job, work));
	reins_ui_unlock();
}

static int cmd_action(const struct shell *sh, size_t argc, char **argv)
{
	int ret = check_on(sh);

	ARG_UNUSED(argc);

	if (ret != 0) {
		return ret;
	}

	STRUCT_SECTION_FOREACH(reins_action, action) {
		if (strcmp(action->name, argv[1]) == 0) {
			struct job job = {.sh = sh, .name = action->name, .action = action->code};

			ret = repeat(&job, action_handler);
			return ret != 0 ? ret : answer(&job);
		}
	}

	return fail(sh, -ENOENT, "Action does not exist", argv[1]);
}

#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE

static int cmd_language(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .extend = add_languages};
	int ret = check_on(sh);

	if (ret != 0) {
		return ret;
	}

	if (argc > 1) {
		ret = reins_language_set(argv[1]);
		if (ret != 0) {
			return fail(sh, ret, "Language does not exist", argv[1]);
		}
	}

	return answer(&job);
}

/* Without a code, this shows the chosen language again. */
static int cmd_preview(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .extend = add_languages};
	int ret = check_on(sh);

	if (ret != 0) {
		return ret;
	}

	ret = reins_settings_preview(argc > 1 ? argv[1] : NULL);
	if (ret != 0) {
		return fail(sh, ret, "Language does not exist", argv[1]);
	}

	return answer(&job);
}

#endif /* CONFIG_REINS_LANGUAGE_SWITCHABLE */

/* The forms that a text with a number has in the current language */
static void print_forms(const struct shell *sh, const struct reins_text_plural *text)
{
	const char *forms[REINS_PLURAL_OTHER + 1];
	size_t count = 0;

	/* The rules of all languages repeat after 100, only a few have one more for millions. */
	for (int number = 0; number <= 100; number++) {
		const char *form = reins_text_plural(text, number);
		bool is_new = true;

		for (size_t i = 0; i < count; i++) {
			is_new = is_new && forms[i] != form;
		}
		if (is_new && count < ARRAY_SIZE(forms)) {
			shell_fprintf_normal(sh, "%s", count > 0 ? "," : "");
			print_string(sh, form);
			forms[count++] = form;
		}
	}
}

/* English is the source, so it needs no translation. */
static void print_translated(const struct shell *sh, bool found)
{
	if (!found && strcmp(reins_language_get()->code, "en") != 0) {
		shell_fprintf_normal(sh, ",\"translated\":false");
	}
}

static void add_texts(struct job *job)
{
	const struct reins_language *language = reins_language_get();
	const char *separator = "";

	add_languages(job);
	shell_fprintf_normal(job->sh, ",\"texts\":[");
	STRUCT_SECTION_FOREACH(reins_text, text) {
		shell_fprintf_normal(job->sh, "%s{\"id\":", separator);
		print_string(job->sh, text->id);
		shell_fprintf_normal(job->sh, ",\"text\":");
		print_string(job->sh, reins_text(text));
		print_translated(job->sh, reins_translation_find(language, text) != NULL);
		shell_fprintf_normal(job->sh, "}");
		separator = ",";
	}
	STRUCT_SECTION_FOREACH(reins_text_plural, text) {
		shell_fprintf_normal(job->sh, "%s{\"id\":", separator);
		print_string(job->sh, text->id);
		shell_fprintf_normal(job->sh, ",\"forms\":[");
		print_forms(job->sh, text);
		shell_fprintf_normal(job->sh, "]");
		print_translated(job->sh, reins_translation_plural_find(language, text) != NULL);
		shell_fprintf_normal(job->sh, "}");
		separator = ",";
	}
	shell_fprintf_normal(job->sh, "]");
}

static int cmd_texts(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .extend = add_texts};
	int ret = check_on(sh);

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return ret != 0 ? ret : answer(&job);
}

static void add_time(struct job *job)
{
	shell_fprintf_normal(job->sh, ",\"time\":%lld,\"stops\":%s", (long long)k_uptime_get(),
			     IS_ENABLED(CONFIG_REINS_SHELL_TIME) ? "true" : "false");
}

static int cmd_wait(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .extend = add_time};
	int ret = check_on(sh);
	unsigned long duration;
	char *end;

	ARG_UNUSED(argc);

	if (ret != 0) {
		return ret;
	}

	duration = strtoul(argv[1], &end, 10);
	if (*end != '\0' || end == argv[1] || duration > INT_MAX) {
		return fail(sh, -EINVAL, "Not a number of milliseconds", argv[1]);
	}
	k_sleep(K_MSEC(duration));

	return answer(&job);
}

#ifdef CONFIG_REINS_SHELL_CAPTURE

#define SERIES_MAX_COUNT 1000

static void series_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(series_work, series_handler);

/* A series of screenshots. It goes on while the user of the shell enters other commands. */
static struct {
	char name[128];
	int64_t start;
	uint32_t count;
	uint32_t interval;
	uint32_t saved;
} series;

static int save_next(void)
{
	char name[sizeof(series.name) + sizeof("-000.ppm")];
	int ret;

	snprintf(name, sizeof(name), "%s-%03u.ppm", series.name, series.saved);
	ret = reins_capture(name);
	series.saved++;
	if (ret != 0) {
		series.saved = series.count;
	} else if (series.saved < series.count) {
		/* From the start and not from now, so that the times do not drift. */
		int64_t next = series.start + (int64_t)series.saved * series.interval;

		k_work_schedule_for_queue(reins_backend.work_queue(), &series_work,
					  K_MSEC(MAX(next - k_uptime_get(), 0)));
	}

	return ret;
}

static void series_handler(struct k_work *work)
{
	int ret;

	ARG_UNUSED(work);

	reins_ui_lock();
	ret = save_next();
	reins_ui_unlock();
	if (ret != 0) {
		LOG_ERR("A screenshot of the series is missing (%d)", ret);
	}
}

static const char *capture_error(int ret)
{
	switch (ret) {
	case 0:
		return NULL;
	case -ENOTSUP:
		return "The display does not use RGB565";
	case -EIO:
		return "The file cannot be written";
	default:
		return "The display cannot be read";
	}
}

static const char *capture(struct job *job)
{
	return capture_error(reins_capture(job->name));
}

static const char *capture_series(struct job *job)
{
	strcpy(series.name, job->name);
	series.count = job->count;
	series.interval = job->interval;
	series.start = k_uptime_get();
	series.saved = 0;

	return capture_error(save_next());
}

static int cmd_capture(const struct shell *sh, size_t argc, char **argv)
{
	struct job job = {.sh = sh, .name = argv[1], .prepare = capture};
	unsigned long count;
	unsigned long interval;
	int ret = check_on(sh);

	if (ret != 0) {
		return ret;
	}
	if (argc == 2) {
		return answer(&job);
	}

	count = shell_strtoul(argc == 4 ? argv[2] : "", 10, &ret);
	interval = shell_strtoul(argc == 4 ? argv[3] : "", 10, &ret);
	if (ret != 0 || !IN_RANGE(count, 1, SERIES_MAX_COUNT) ||
	    !IN_RANGE(interval, 1, MSEC_PER_SEC)) {
		return fail(sh, -EINVAL, "A series needs a number of files and a time in ms",
			    argv[1]);
	}
	if (strlen(argv[1]) >= sizeof(series.name)) {
		return fail(sh, -EINVAL, "The name of a series is too long", argv[1]);
	}
	if (series.saved < series.count) {
		return fail(sh, -EBUSY, "Another series is not complete", argv[1]);
	}
	job.count = count;
	job.interval = interval;
	job.prepare = capture_series;

	return answer(&job);
}

#endif /* CONFIG_REINS_SHELL_CAPTURE */

SHELL_STATIC_SUBCMD_SET_CREATE(
	reins_commands,
	SHELL_CMD_ARG(action, NULL,
		      SHELL_HELP("Trigger an action, as if an input device had done it", "<name>"),
		      cmd_action, 2, 0),
#ifdef CONFIG_REINS_SHELL_CAPTURE
	SHELL_CMD_ARG(capture, NULL,
		      SHELL_HELP("Save a screenshot on the PC, in the format PPM, or a series: "
				 "<file>-000.ppm and so on, one each <ms>",
				 "<file> [<count> <ms>]"),
		      cmd_capture, 2, 2),
#endif
	SHELL_CMD_ARG(fit, NULL, SHELL_HELP("Find texts that are cut, shortened or covered", ""),
		      cmd_fit, 1, 0),
#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
	SHELL_CMD_ARG(language, NULL, SHELL_HELP("Show or change the language", "[<code>]"),
		      cmd_language, 1, 1),
#endif
	SHELL_CMD_ARG(open, NULL, SHELL_HELP("Open a page", "<app>[/<page>]"), cmd_open, 2, 0),
#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
	SHELL_CMD_ARG(preview, NULL,
		      SHELL_HELP("Show a language without choosing it, or end this", "[<code>]"),
		      cmd_preview, 1, 1),
#endif
	SHELL_CMD_ARG(screen, NULL, SHELL_HELP("Tell what the user sees", ""), cmd_screen, 1, 0),
	SHELL_CMD_ARG(texts, NULL, SHELL_HELP("List all texts in the current language", ""),
		      cmd_texts, 1, 0),
	SHELL_CMD_ARG(wait, NULL, SHELL_HELP("Wait, then tell the time in ms", "<ms>"), cmd_wait, 2,
		      0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(reins, &reins_commands, "Operate the GUI, made for tests", NULL);
