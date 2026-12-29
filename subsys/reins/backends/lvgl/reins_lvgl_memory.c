/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Finds pages that leave widget memory behind.
 *
 * What matters is the memory that does not belong to the content of any page:
 * the screen, the theme and the like. It has to be the same after every page
 * change. The size of a container is not constant, because LVGL also enlarges
 * the list of children of the screen. So the check only compares states with
 * the same number of containers.
 *
 * With a transition, the old page closes later than the new one opens. If one of the two
 * changes in the meantime, nobody can tell which one needs the memory. Then there is no
 * check at this page change.
 *
 * The widgets of a dialog are not counted. While it is open, its widgets can need more, for
 * example to scroll. So a page change in that time reports nothing.
 *
 * Labels and some other widgets also add themselves to the list of events of the
 * display. LVGL does not release all of its memory when they are deleted, so
 * this list is left out.
 *
 * If the theme lets texts roll or bars glide, animations start and end while a page is open, so
 * they are left out, too.
 */

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <lvgl_mem.h>
/* For the list of events of the display. LVGL can change this header at any time. */
#include <lvgl_private.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* In use with one container, without the content of the page */
static size_t baseline;
/* Closed while no other page was open. It is checked when the next one opens. */
static const struct reins_page *unchecked;
/* What the open dialog needs, and what was in use before it */
#ifdef CONFIG_REINS_DIALOG
static size_t dialog_size;
static size_t dialog_before;
static bool dialog_open;
#else
#define dialog_size 0U
#define dialog_open false
#endif

/*
 * How much an allocation adds to the statistics of the heap. It takes whole units
 * of 8 bytes there, together with a header that the statistics do not count.
 */
static size_t heap_size(size_t size)
{
	bool large = sizeof(void *) > 4 || CONFIG_LV_Z_MEM_POOL_SIZE / 8 > 0x7fff;
	size_t header = large ? 8 : 4;

	return size > 0 ? ROUND_UP(size + header, 8) - header : 0;
}

/* What the list of events of the display needs in the heap, with its entries */
static size_t event_list_size(void)
{
	const lv_array_t *events = &lv_display_get_default()->event_list.array;

	return heap_size(events->capacity * events->element_size) +
	       events->size * heap_size(sizeof(lv_event_dsc_t));
}

/* What the animations need in the heap. Each one has two pointers to the others in the list. */
static size_t animations_size(void)
{
	if (!IS_ENABLED(CONFIG_REINS_LVGL_TEXT_ROLL) && !IS_ENABLED(CONFIG_REINS_LVGL_BAR_GLIDE)) {
		return 0;
	}

	return lv_anim_count_running() * heap_size(sizeof(lv_anim_t) + 2 * sizeof(void *));
}

static size_t used(void)
{
	struct sys_memory_stats stats = {0};

	(void)lvgl_heap_stats(&stats);

	return stats.allocated_bytes - event_list_size() - animations_size() - dialog_size;
}

static void compare(const struct reins_page *page, size_t now, size_t expected)
{
	if (!dialog_open && now > expected) {
		LOG_WRN("Page %s/%s has left %zu bytes of widget memory behind", page->app->name,
			page->name, now - expected);
	}
}

#ifdef CONFIG_REINS_DIALOG
void reins_lvgl_memory_dialog_create(void)
{
	dialog_before = used();
}

void reins_lvgl_memory_dialog_created(void)
{
	dialog_size = used() - dialog_before;
	dialog_open = true;
}

void reins_lvgl_memory_dialog_deleted(void)
{
	dialog_size = 0;
	dialog_open = false;
}
#endif /* CONFIG_REINS_DIALOG */

void reins_lvgl_memory_create(struct reins_lvgl_window *window)
{
	window->memory.before = used();
}

void reins_lvgl_memory_created(struct reins_lvgl_window *window,
			       const struct reins_lvgl_window *other)
{
	window->memory.empty = used();

	if (other == NULL) {
		if (unchecked != NULL) {
			compare(unchecked, window->memory.empty, baseline);
			unchecked = NULL;
		}
		baseline = window->memory.empty;
	}
}

void reins_lvgl_memory_shown(struct reins_lvgl_window *window)
{
	window->memory.shown = used();
	window->memory.content = window->memory.shown - window->memory.empty;
	window->memory.changed = false;
}

void reins_lvgl_memory_moved(struct reins_lvgl_window *window)
{
	window->memory.changed = used() != window->memory.shown;
}

void reins_lvgl_memory_deleted(const struct reins_lvgl_window *window,
			       const struct reins_lvgl_window *other)
{
	size_t now = used();

	if (!window->shown) {
		/* The page has not opened, nothing else has changed since then. */
		compare(window->page, now, window->memory.before);
		baseline += now - window->memory.before;
	} else if (other != NULL && other->memory.changed) {
		LOG_DBG("No memory check for %s/%s", window->page->app->name, window->page->name);
	} else if (other != NULL) {
		now -= other->memory.content;
		compare(window->page, now, baseline);
		baseline = now;
	} else {
		unchecked = window->page;
	}
}
