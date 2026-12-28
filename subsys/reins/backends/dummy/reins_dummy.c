/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/backends/dummy.h>

#include "reins_internal.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

/* Instead of drawing, a container only remembers these. */
struct container {
	const struct reins_page *page;
	uint16_t focus;
};

struct action_item {
	struct k_work work;
	reins_action_t action;
	bool handled;
};

static K_THREAD_STACK_DEFINE(ui_stack, CONFIG_REINS_BACKEND_DUMMY_THREAD_STACK_SIZE);
static struct k_work_q ui_queue;
static bool initialized;

/* During a page change, there are two. */
static struct container containers[2];
static struct container *visible;

static int dummy_init(void)
{
	const struct k_work_queue_config config = {.name = "reins_dummy"};

	k_work_queue_init(&ui_queue);
	k_work_queue_start(&ui_queue, ui_stack, K_THREAD_STACK_SIZEOF(ui_stack),
			   CONFIG_REINS_BACKEND_DUMMY_THREAD_PRIORITY, &config);
	initialized = true;
	LOG_INF("Dummy backend, nothing appears on a display");

	return 0;
}

static struct k_work_q *dummy_work_queue(void)
{
	return &ui_queue;
}

static void *dummy_container_create(const struct reins_page *page)
{
	ARRAY_FOR_EACH_PTR(containers, container) {
		if (container->page == NULL) {
			container->page = page;
			container->focus = 0;
			return container;
		}
	}

	return NULL;
}

static void dummy_container_show(void *container)
{
	visible = container;
}

static void dummy_container_delete(void *container)
{
	struct container *deleted = container;

	deleted->page = NULL;
	if (visible == deleted) {
		visible = NULL;
	}
}

static uint16_t dummy_focus_get(void *container)
{
	return ((struct container *)container)->focus;
}

static void dummy_focus_set(void *container, uint16_t position)
{
	((struct container *)container)->focus = position;
}

static void dummy_action(reins_action_t action)
{
	(void)reins_backend_action(action);
}

/* Longer texts are cut off. */
static char status_line[128];

#ifdef CONFIG_REINS_STATUS_BAR

static void add_status(const char *format, const char *text)
{
	size_t used = strlen(status_line);

	snprintk(&status_line[used], sizeof(status_line) - used, format, text);
}

static void dummy_status_bar_show(const struct reins_status *status)
{
	status_line[0] = '\0';
	if (status == NULL) {
		return;
	}

	if (status->control != 0) {
		add_status("[%s] ", reins_action_name(status->control));
	}
	add_status("%s", status->title);

	for (const struct reins_status_item *item = reins_status_item_next(NULL); item != NULL;
	     item = reins_status_item_next(item)) {
		const char *text = item->text();

		if (text != NULL) {
			add_status(" | %s", text);
		}
	}
}

#else

#define dummy_status_bar_show NULL

#endif /* CONFIG_REINS_STATUS_BAR */

#define DUMMY_BACKEND                                                                              \
	{                                                                                          \
		.init = dummy_init,                                                                \
		.work_queue = dummy_work_queue,                                                    \
		.container_create = dummy_container_create,                                        \
		.container_show = dummy_container_show,                                            \
		.container_delete = dummy_container_delete,                                        \
		.focus_get = dummy_focus_get,                                                      \
		.focus_set = dummy_focus_set,                                                      \
		.action = dummy_action,                                                            \
		.status_bar_show = dummy_status_bar_show,                                          \
	}

const struct reins_backend reins_dummy_backend = DUMMY_BACKEND;

/* Weak, so that a test can wrap the functions above. */
__weak const struct reins_backend reins_backend = DUMMY_BACKEND;

void reins_dummy_sync(void)
{
	if (initialized) {
		k_work_queue_drain(&ui_queue, false);
		/* In the meantime, the queue has refused work of other threads. */
		reins_core_wake();
	}
}

const struct reins_page *reins_dummy_visible(void)
{
	return visible != NULL ? visible->page : NULL;
}

static void action_handler(struct k_work *work)
{
	struct action_item *item = CONTAINER_OF(work, struct action_item, work);

	item->handled = reins_backend_action(item->action);
}

bool reins_dummy_action(reins_action_t action)
{
	struct action_item item = {.action = action};
	struct k_work_sync sync;

	if (!initialized) {
		return false;
	}

	k_work_init(&item.work, action_handler);
	k_work_submit_to_queue(&ui_queue, &item.work);
	k_work_flush(&item.work, &sync);
	reins_dummy_sync();

	return item.handled;
}

void reins_dummy_focus_set(uint16_t position)
{
	if (visible != NULL) {
		visible->focus = position;
	}
}

uint16_t reins_dummy_focus_get(void)
{
	return visible != NULL ? visible->focus : 0;
}

const char *reins_dummy_status_bar(void)
{
	return status_line;
}
