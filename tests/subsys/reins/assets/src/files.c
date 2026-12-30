/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>
#include <reins_assets.h>

#include "reins_assets_sim.h"
#include "reins_lvgl_internal.h"

/* Longer than a page change, and much shorter than loading a picture */
#define PAGE_OPENS K_MSEC(20)

/* Longer than loading a picture after a page change with a transition */
#define SETTLE K_MSEC(1500)

/* The size of a picture that fills the display */
#define PICTURE_SIZE (320 * 240 * 2)

static lv_obj_t *container;

/* A widget on the page that passes its events on to the container */
static lv_obj_t *child;

REINS_TEXT_DEFINE(files_title, "Files");

REINS_APP_DEFINE(files, &files_title, "main", struct reins_no_state);

/* Each page shows the first of its pictures. */
static int files_open(struct reins_page_context *ctx)
{
	container = reins_lvgl_container(ctx);
	child = lv_obj_create(container);
	lv_obj_set_event_bubble(child, true);
	if (ctx->page->assets != NULL) {
		reins_lvgl_set_background(ctx, ctx->page->assets[0]);
	}

	return 0;
}

REINS_PAGE_DEFINE(files, main, &files_title, struct reins_no_state, .open = files_open);
REINS_PAGE_DEFINE(files, bright, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_bright));
REINS_PAGE_DEFINE(files, also_bright, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_bright));
REINS_PAGE_DEFINE(files, small, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_small));
/* Together they need exactly the budget. */
REINS_PAGE_DEFINE(files, full, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_bright, &asset_hole));
REINS_PAGE_DEFINE(files, dark, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_dark));
REINS_PAGE_DEFINE(files, huge, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_huge));
/* Together they need more than the budget. */
REINS_PAGE_DEFINE(files, both, &files_title, struct reins_no_state, .open = files_open,
		  .assets = REINS_ASSETS(&asset_bright, &asset_dark));

/*
 * Helpers
 */

/* Does the visible page show its picture? */
static bool has_picture(void)
{
	const void *picture;

	lvgl_lock();
	picture = lv_obj_get_style_bg_image_src(container, LV_PART_MAIN);
	lvgl_unlock();

	return picture != NULL;
}

static bool is_loading(void)
{
	bool loading;

	lvgl_lock();
	loading = reins_lvgl_assets_are_loading();
	lvgl_unlock();

	return loading;
}

static size_t size_in_ram(void)
{
	size_t size;

	lvgl_lock();
	size = reins_lvgl_assets_size();
	lvgl_unlock();

	return size;
}

static void open_page(const char *name, k_timeout_t timeout)
{
	zassert_ok(reins_open(name, NULL, 0));
	k_sleep(timeout);
}

static const struct reins_assets_sim_file *file_of(const char *name)
{
	const struct reins_assets_sim_file *file = reins_assets_sim_files;

	while (file->name != NULL && strcmp(file->name, name) != 0) {
		file++;
	}
	zassert_not_null(file->name);

	return file;
}

static void restore(const char *name)
{
	const struct reins_assets_sim_file *file = file_of(name);

	zassert_ok(reins_assets_sim_write(name, file->data, file->size));
}

/* Only the picture of the page "dark" is in RAM after this. */
static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	restore("dark");
	restore("bright");
	open_page("files/dark", SETTLE);
	open_page("files/main", SETTLE);
}

/**
 * @brief Verify that a page opens at once, and that its picture follows.
 *
 * @details
 * Act:
 * - Open a page whose picture is not in RAM.
 * - Go back, and open it again.
 *
 * Assert:
 * - The page is there before its picture, and has it a little later. The widgets on the page do not
 *   get it.
 * - The second time, the page has its picture from the start.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_asset_files, test_picture_follows)
{
	open_page("files/bright", PAGE_OPENS);
	zassert_false(has_picture());
	zassert_true(is_loading());
	k_sleep(SETTLE);
	zassert_true(has_picture());
	zassert_false(is_loading());
	zassert_is_null(lv_obj_get_style_bg_image_src(child, LV_PART_MAIN));

	open_page("files/main", SETTLE);
	open_page("files/bright", PAGE_OPENS);
	zassert_true(has_picture());
	zassert_false(is_loading());
}

/**
 * @brief Verify that a budget for one picture is enough for pages with different ones.
 *
 * @details
 * Act:
 * - Open two pages with different pictures, one after the other, 20 times.
 *
 * Assert:
 * - Each page gets its picture.
 * - There is always exactly one picture in RAM, so nothing gets lost.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_asset_files, test_budget_for_one)
{
	for (int i = 0; i < 20; i++) {
		open_page(i % 2 == 0 ? "files/bright" : "files/dark", SETTLE);
		zassert_true(has_picture(), "Round %d", i);
		zassert_equal(size_in_ram(), PICTURE_SIZE, "Round %d", i);
	}
}

/**
 * @brief Verify that nothing goes wrong if the user is faster than the pictures.
 *
 * @details
 * Act:
 * - Leave a page before its picture is loaded.
 * - Change between the pages at different times, also in the middle of a transition.
 *
 * Assert:
 * - The loader stops soon after the user has left the page, and keeps no memory for it.
 * - At the end, the page has its picture, and only this picture is in RAM.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_asset_files, test_user_is_faster)
{
	static const char *const pages[] = {"files/bright", "files/dark", "files/main"};

	/* A picture needs longer than two transitions. */
	open_page("files/bright", K_MSEC(CONFIG_REINS_TRANSITION_DURATION + 40));
	zassert_true(is_loading());
	open_page("files/main", K_MSEC(CONFIG_REINS_TRANSITION_DURATION + 40));
	zassert_false(is_loading());
	zassert_equal(size_in_ram(), 0);

	for (int i = 0; i < 100; i++) {
		open_page(pages[i % ARRAY_SIZE(pages)], K_MSEC(i * 37 % 400));
	}
	open_page("files/bright", SETTLE);
	zassert_true(has_picture());
	zassert_equal(size_in_ram(), PICTURE_SIZE);
}

/**
 * @brief Verify that a page without a good file has the plain background, until the file is good.
 *
 * @details
 * Act:
 * - Open a page while its file does not exist, is empty, too short, too long, or has another
 *   header.
 * - Put the good file back, and open the page again.
 * - Remove the file and open the page. Then put it back, and open another page with this picture.
 *
 * Assert:
 * - The page opens each time, without a picture, and nothing stays in RAM for it.
 * - With the good file, the page has its picture, and the other page, too.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_asset_files, test_bad_files)
{
	static uint8_t data[PICTURE_SIZE + sizeof(lv_image_header_t) + 1];
	const struct reins_assets_sim_file *good = file_of("bright");
	const struct {
		const char *what;
		size_t size;
		/* The position of a byte that is wrong, or -1 */
		int wrong;
	} files[] = {
		{"empty", 0, -1},
		{"only a part of the header", 5, -1},
		{"only the header", sizeof(lv_image_header_t), -1},
		{"too short", sizeof(data) - 2, -1},
		{"too long", sizeof(data), -1},
		{"no picture", sizeof(data) - 1, 0},
		{"another format", sizeof(data) - 1, 1},
		{"compressed", sizeof(data) - 1, 2},
		{"another width", sizeof(data) - 1, 5},
		{"another height", sizeof(data) - 1, 6},
	};

	zassert_equal(good->size, sizeof(data) - 1);

	zassert_ok(fs_unlink(CONFIG_REINS_ASSETS_PATH "/bright.bin"));
	open_page("files/bright", SETTLE);
	zassert_false(has_picture());
	zassert_false(is_loading());

	ARRAY_FOR_EACH_PTR(files, file) {
		open_page("files/main", SETTLE);
		memcpy(data, good->data, good->size);
		if (file->wrong >= 0) {
			data[file->wrong] ^= 0xff;
		}
		zassert_ok(reins_assets_sim_write("bright", data, file->size));
		open_page("files/bright", SETTLE);
		zassert_false(has_picture(), "%s", file->what);
		zassert_false(is_loading(), "%s", file->what);
	}

	open_page("files/main", SETTLE);
	restore("bright");
	open_page("files/bright", SETTLE);
	zassert_true(has_picture());

	/* The picture of "dark" replaces it in RAM. */
	open_page("files/dark", SETTLE);
	zassert_ok(fs_unlink(CONFIG_REINS_ASSETS_PATH "/bright.bin"));
	open_page("files/bright", SETTLE);
	zassert_false(has_picture());
	restore("bright");
	open_page("files/also_bright", SETTLE);
	zassert_true(has_picture());
}

/**
 * @brief Verify that all pictures of a page load if they fit, whatever was in RAM before.
 *
 * @details
 * Arrange:
 * - A page with a small picture is open, so there is no space for a large one yet.
 *
 * Act:
 * - Open a page with two pictures that need the whole budget. The large one has to wait.
 *
 * Assert:
 * - Both are in RAM.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_asset_files, test_whole_budget)
{
	open_page("files/small", SETTLE);
	open_page("files/full", SETTLE);

	zassert_true(has_picture());
	zassert_equal(size_in_ram(), CONFIG_REINS_ASSETS_BUDGET);
}

/**
 * @brief Verify that pages with too much for the budget still open.
 *
 * @details
 * Act:
 * - Open a page with a picture that is larger than the budget.
 * - Open a page with two pictures that only fit alone.
 *
 * Assert:
 * - The first page has no picture, and the one that was in RAM is still there.
 * - The second page keeps the picture that was in RAM before, and shows no other one. Nothing
 *   waits.
 *
 * @ingroup bridle_reins_assets_tests
 */
ZTEST(reins_asset_files, test_too_large)
{
	open_page("files/huge", SETTLE);
	zassert_false(has_picture());
	zassert_false(is_loading());
	zassert_equal(size_in_ram(), PICTURE_SIZE);

	open_page("files/both", SETTLE);
	zassert_false(has_picture());
	zassert_false(is_loading());
	zassert_equal(size_in_ram(), PICTURE_SIZE);
}

ZTEST_SUITE(reins_asset_files, NULL, NULL, before, NULL, NULL);
