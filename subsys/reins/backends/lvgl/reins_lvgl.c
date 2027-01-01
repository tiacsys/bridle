/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * All pages are on one screen of LVGL, below the status bar. Each open page has a
 * container there, which is hidden until the page has opened without an error.
 */

#include <errno.h>

#include <zephyr/drivers/display.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>
#include <lvgl_display.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_REGISTER(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

#ifdef CONFIG_LV_Z_AUTO_INIT
BUILD_ASSERT(CONFIG_REINS_INIT_PRIORITY > CONFIG_LV_Z_INIT_PRIORITY,
	     "Reins has to start after LVGL, increase CONFIG_REINS_INIT_PRIORITY");
#endif

/*
 * Together more widget memory than an empty container needs, with its group for the focus.
 * These are several parts, because LVGL does not need the memory in one piece either.
 */
#define CONTAINER_PARTS     4
#define CONTAINER_PART_SIZE (sizeof(void *) > 4 ? 128 : 80)

/* The most that reins_lvgl_has_blocks() can check */
#define MAX_BLOCKS 8

/* The only one so far */
static lv_display_t *display;
static bool display_on;

/* During a page change, there are two. */
static struct reins_lvgl_window windows[2];
static struct reins_lvgl_window *visible;

static struct reins_lvgl_window *other_window(const struct reins_lvgl_window *window)
{
	struct reins_lvgl_window *other = window == &windows[0] ? &windows[1] : &windows[0];

	return other->page != NULL ? other : NULL;
}

static const struct device *display_device(void)
{
	const struct lvgl_disp_data *data = lv_display_get_user_data(display);

	return data->display_dev;
}

static int lvgl_backend_init(void)
{
	int ret;

	if (!IS_ENABLED(CONFIG_LV_Z_AUTO_INIT)) {
		ret = lvgl_init();
		if (ret != 0) {
			LOG_ERR("LVGL does not start (%d)", ret);
			return ret;
		}
	}

	/* The automatic start of LVGL does not report errors in any other way. */
	if (k_work_queue_thread_get(lvgl_get_workqueue()) == NULL) {
		LOG_ERR("LVGL has not started, is the display ready?");
		return -ENODEV;
	}

	/* The UI thread is already running. */
	lvgl_lock();
	display = lv_display_get_default();
	ret = reins_lvgl_theme_init(display);
	if (ret == 0) {
		ret = reins_lvgl_focus_init(display);
	}
	if (ret == 0) {
		ret = reins_lvgl_status_bar_init(display);
	}
	if (ret == 0) {
		ret = reins_lvgl_dialog_init(display);
	}
	if (ret == 0) {
		ret = reins_lvgl_transition_init(display);
	}
	lvgl_unlock();
	if (ret != 0) {
		LOG_ERR("The LVGL backend does not start (%d)", ret);
		return ret;
	}

	LOG_INF("LVGL backend initialized, display %s, %d x %d", display_device()->name,
		(int)lv_display_get_horizontal_resolution(display),
		(int)lv_display_get_vertical_resolution(display));

	return 0;
}

/* Functions, because these are macros without CONFIG_LV_Z_LVGL_MUTEX. */
static void lock(void)
{
	lvgl_lock();
}

static void unlock(void)
{
	lvgl_unlock();
}

static void *container_create(const struct reins_page *page)
{
	struct reins_lvgl_window *window = windows[0].page == NULL ? &windows[0] : &windows[1];

	__ASSERT(window->page == NULL, "There are never more than two open pages");

	/*
	 * LVGL does not check all of its allocations, so ask before. This is no error yet:
	 * Reins closes the old page and tries it again.
	 */
	if (!reins_lvgl_has_blocks(CONTAINER_PARTS, CONTAINER_PART_SIZE)) {
		return NULL;
	}

	*window = (struct reins_lvgl_window){0};
	reins_lvgl_memory_create(window);

	if (reins_lvgl_focus_create(window) != 0) {
		return NULL;
	}

	window->obj = lv_obj_create(lv_display_get_screen_active(display));
	if (window->obj == NULL) {
		reins_lvgl_focus_delete(window);
		return NULL;
	}

	if (reins_lvgl_theme.page != NULL) {
		reins_lvgl_theme.page(window->obj);
	}
	lv_obj_set_size(window->obj, LV_PCT(100), LV_PCT(100));
	reins_lvgl_status_bar_leave_space(display, page, window->obj);
	lv_obj_set_hidden(window->obj, true);
	reins_lvgl_memory_created(window, other_window(window));
	window->page = page;
	reins_lvgl_assets_open(window, page);

	return window;
}

static void activate(struct reins_lvgl_window *window)
{
	lv_obj_set_hidden(window->obj, false);
	window->shown = true;
	reins_lvgl_focus_show(window);
	reins_lvgl_focus_roll(true);
	reins_lvgl_memory_shown(window);
}

static void container_show(void *container)
{
	struct reins_lvgl_window *window = container;
	int ret;

	if (visible != NULL) {
		lv_obj_set_hidden(visible->obj, true);
	}
	visible = window;
	if (window->shown) {
		/* It was already active during the transition. */
		reins_lvgl_transition_end();
		reins_lvgl_memory_moved(window);
	} else {
		activate(window);
	}

	if (display_on) {
		return;
	}

	/* Draw first, so that nobody sees the old content of the display. */
	lv_refr_now(display);
	ret = display_blanking_off(display_device());
	if (ret != 0 && ret != -ENOSYS) {
		LOG_ERR("Display %s does not switch on (%d)", display_device()->name, ret);
		/* The next page change tries it again. */
		return;
	}
	display_on = true;
}

#ifndef CONFIG_REINS_TRANSITION_NONE

static bool transition_start(void *from, void *to, enum reins_direction direction)
{
	/* Nobody would see the transition if the display is not on. */
	if (!display_on || !reins_lvgl_transition_has_memory()) {
		return false;
	}

	activate(to);
	reins_lvgl_focus_hide(from);
	reins_lvgl_transition_start(from, to, direction);

	return true;
}

#endif /* !CONFIG_REINS_TRANSITION_NONE */

static void container_delete(void *container)
{
	struct reins_lvgl_window *window = container;

	reins_lvgl_focus_delete(window);
	lv_obj_delete(window->obj);
	reins_lvgl_assets_close(window);
	if (visible == window) {
		visible = NULL;
	}
	reins_lvgl_memory_deleted(window, other_window(window));
	window->page = NULL;
}

static uint16_t focus_get(void *container)
{
	return reins_lvgl_focus_get(container);
}

static void focus_set(void *container, uint16_t position)
{
	reins_lvgl_focus_set(container, position);
}

const struct reins_backend reins_backend = {
	.init = lvgl_backend_init,
	.work_queue = lvgl_get_workqueue,
	.lock = lock,
	.unlock = unlock,
	.container_create = container_create,
	.container_show = container_show,
#ifndef CONFIG_REINS_TRANSITION_NONE
	.transition_start = transition_start,
#endif
	.container_delete = container_delete,
	.focus_get = focus_get,
	.focus_set = focus_set,
#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
	.language_changed = reins_lvgl_language_changed,
#endif
	.action = reins_lvgl_focus_action,
#ifdef CONFIG_REINS_STATUS_BAR
	.status_bar_show = reins_lvgl_status_bar_show,
#endif
#ifdef CONFIG_REINS_DIALOG
	.dialog_show = reins_lvgl_dialog_show,
	.dialog_hide = reins_lvgl_dialog_hide,
	.dialog_focus_get = reins_lvgl_dialog_focus_get,
	.dialog_fits = reins_lvgl_dialog_fits,
#endif
#ifdef CONFIG_REINS_SHELL
	.settle = reins_lvgl_settle,
	.describe = reins_lvgl_describe,
	.check_fit = reins_lvgl_check_fit,
#endif
};

bool reins_lvgl_has_blocks(size_t count, size_t size)
{
	void *blocks[MAX_BLOCKS];
	size_t allocated = 0;

	__ASSERT_NO_MSG(count <= MAX_BLOCKS);

	while (allocated < count) {
		blocks[allocated] = lv_malloc(size);
		if (blocks[allocated] == NULL) {
			break;
		}
		allocated++;
	}

	for (size_t i = 0; i < allocated; i++) {
		lv_free(blocks[i]);
	}

	return allocated == count;
}

bool reins_lvgl_has_memory(size_t size)
{
	void *memory = lv_malloc(size);

	if (memory == NULL) {
		LOG_ERR("Not enough widget memory, increase CONFIG_LV_Z_MEM_POOL_SIZE");
		return false;
	}
	lv_free(memory);

	return true;
}

lv_obj_t *reins_lvgl_container(const struct reins_page_context *ctx)
{
	return ((const struct reins_lvgl_window *)ctx->container)->obj;
}
