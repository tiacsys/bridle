/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/backends/dummy.h>

#include "test_backend.h"

static K_MUTEX_DEFINE(mutex);
static int containers;
static int failing_creates;
static int failing_dialogs;
static bool transitions;
static atomic_t submitted;
static atomic_t language_changes;

static char trace[512];
static size_t trace_len;

void trace_add(const char *format, ...)
{
	va_list args;

	if (trace_len > 0 && trace_len < sizeof(trace) - 1) {
		trace[trace_len++] = ' ';
	}

	va_start(args, format);
	trace_len += vsnprintf(&trace[trace_len], sizeof(trace) - trace_len, format, args);
	va_end(args);
	zassert_true(trace_len < sizeof(trace), "trace is full");
}

const char *trace_get(void)
{
	return trace;
}

void trace_clear(void)
{
	trace_len = 0;
	trace[0] = '\0';
}

const char *test_backend_visible(void)
{
	static char name[32];
	const struct reins_page *page = reins_dummy_visible();

	if (page == NULL) {
		return "";
	}
	snprintf(name, sizeof(name), "%s/%s", page->app->name, page->name);

	return name;
}

int test_backend_containers(void)
{
	return containers;
}

void test_backend_fail_create(int calls)
{
	failing_creates = calls;
}

void test_backend_fail_dialog(int calls)
{
	failing_dialogs = calls;
}

void test_backend_transitions(bool on)
{
	transitions = on;
}

void test_backend_end_transition(void)
{
#ifdef CONFIG_REINS_PAGE_TRANSITIONS
	reins_backend_transition_done();
#endif
	reins_dummy_sync();
}

int test_backend_submitted(void)
{
	return atomic_get(&submitted);
}

bool test_backend_is_locked(void)
{
	return mutex.owner == k_current_get();
}

static void test_lock(void)
{
	(void)k_mutex_lock(&mutex, K_FOREVER);
}

static void test_unlock(void)
{
	zassert_ok(k_mutex_unlock(&mutex));
}

/* Reins has to be on the UI thread and to hold the lock whenever it uses the toolkit. */
static void check_context(void)
{
	zassert_equal(k_current_get(), k_work_queue_thread_get(reins_dummy_backend.work_queue()));
	zassert_true(test_backend_is_locked(), "Reins has not locked the toolkit");
}

static int test_init(void)
{
	return IS_ENABLED(CONFIG_TEST_BROKEN_BACKEND) ? -EIO : reins_dummy_backend.init();
}

/* Reins asks for the queue each time that it submits work. */
static struct k_work_q *test_work_queue(void)
{
	(void)atomic_inc(&submitted);

	return reins_dummy_backend.work_queue();
}

static void *test_container_create(const struct reins_page *page)
{
	void *container;

	check_context();

	if (failing_creates > 0) {
		failing_creates--;
		return NULL;
	}

	container = reins_dummy_backend.container_create(page);
	zassert_not_null(container, "more than two containers");
	containers++;

	return container;
}

static void test_container_show(void *container)
{
	check_context();
	reins_dummy_backend.container_show(container);
	trace_add("show:%s", test_backend_visible());
}

static bool test_transition_start(void *from, void *to, enum reins_direction direction)
{
	check_context();
	zassert_not_null(from);
	zassert_not_null(to);
	zassert_not_equal(from, to);
	if (!transitions) {
		return false;
	}
	trace_add(direction == REINS_DIRECTION_FORWARD ? "forward" : "backward");

	return true;
}

static void test_container_delete(void *container)
{
	check_context();
	zassert_true(containers > 0);
	containers--;
	trace_add("delete");
	reins_dummy_backend.container_delete(container);
}

static uint16_t test_focus_get(void *container)
{
	check_context();
	return reins_dummy_backend.focus_get(container);
}

static void test_focus_set(void *container, uint16_t position)
{
	check_context();
	reins_dummy_backend.focus_set(container, position);
}

static void test_action(reins_action_t action)
{
	check_context();
	reins_dummy_backend.action(action);
}

static void test_status_bar_show(const struct reins_status *status)
{
	check_context();
	reins_dummy_backend.status_bar_show(status);
}

/* Not in the trace, because a test can change the language very often */
static void test_language_changed(void)
{
	check_context();
	(void)atomic_inc(&language_changes);
}

int test_backend_language_changes(void)
{
	return atomic_get(&language_changes);
}

/* Only the shell commands ask for this. */
static bool test_settle(void)
{
	check_context();

	return true;
}

#ifdef CONFIG_REINS_DIALOG

static bool test_dialog_show(const struct reins_dialog_view *view)
{
	check_context();
	if (failing_dialogs > 0) {
		failing_dialogs--;
		return false;
	}
	trace_add("dialog:%s", view->dialog->title);

	return reins_dummy_backend.dialog_show(view);
}

static void test_dialog_hide(void)
{
	check_context();
	trace_add("hide");
	reins_dummy_backend.dialog_hide();
}

static uint16_t test_dialog_focus_get(void)
{
	check_context();

	return reins_dummy_backend.dialog_focus_get();
}

/* The page asks before it opens a dialog. */
static bool test_dialog_fits(const struct reins_dialog_view *view)
{
	ARG_UNUSED(view);
	check_context();

	return failing_dialogs == 0;
}

#endif /* CONFIG_REINS_DIALOG */

const struct reins_backend reins_backend = {
	.init = test_init,
	.work_queue = test_work_queue,
	.lock = test_lock,
	.unlock = test_unlock,
	.container_create = test_container_create,
	.container_show = test_container_show,
	.transition_start = test_transition_start,
	.container_delete = test_container_delete,
	.focus_get = test_focus_get,
	.focus_set = test_focus_set,
	.action = test_action,
	.status_bar_show = test_status_bar_show,
	.language_changed = test_language_changed,
	.settle = test_settle,
#ifdef CONFIG_REINS_DIALOG
	.dialog_show = test_dialog_show,
	.dialog_hide = test_dialog_hide,
	.dialog_focus_get = test_dialog_focus_get,
	.dialog_fits = test_dialog_fits,
#endif
};
