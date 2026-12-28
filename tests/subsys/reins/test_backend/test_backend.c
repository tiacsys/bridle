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

static int containers;
static int failing_creates;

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

static int test_init(void)
{
	return IS_ENABLED(CONFIG_TEST_BROKEN_BACKEND) ? -EIO : reins_dummy_backend.init();
}

static struct k_work_q *test_work_queue(void)
{
	return reins_dummy_backend.work_queue();
}

static void *test_container_create(const struct reins_page *page)
{
	void *container;

	zassert_equal(k_current_get(), k_work_queue_thread_get(test_work_queue()));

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
	reins_dummy_backend.container_show(container);
	trace_add("show:%s", test_backend_visible());
}

static void test_container_delete(void *container)
{
	zassert_true(containers > 0);
	containers--;
	trace_add("delete");
	reins_dummy_backend.container_delete(container);
}

static uint16_t test_focus_get(void *container)
{
	return reins_dummy_backend.focus_get(container);
}

static void test_focus_set(void *container, uint16_t position)
{
	reins_dummy_backend.focus_set(container, position);
}

static void test_action(reins_action_t action)
{
	reins_dummy_backend.action(action);
}

static void test_status_bar_show(const struct reins_status *status)
{
	reins_dummy_backend.status_bar_show(status);
}

const struct reins_backend reins_backend = {
	.init = test_init,
	.work_queue = test_work_queue,
	.container_create = test_container_create,
	.container_show = test_container_show,
	.container_delete = test_container_delete,
	.focus_get = test_focus_get,
	.focus_set = test_focus_set,
	.action = test_action,
	.status_bar_show = test_status_bar_show,
};
