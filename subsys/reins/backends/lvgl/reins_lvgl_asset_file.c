/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Pictures of pages that come from files. LVGL can only draw them from RAM.
 *
 * A thread with a low priority loads them, so the page opens at once and the picture follows. The
 * table below says which pictures are in RAM and which pages use them. Only the thread that has the
 * lock of LVGL changes it. The loader does not hold the lock while it reads a file.
 *
 *    EMPTY -> WANTED -> LOADING -> LOADED -> EMPTY, when another picture needs the space
 *                ^         |-----> WAITING, until the page before this one has closed
 *                |---------|-----> FAILED, until no page uses it any more
 */

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>
#include <lvgl_private.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/asset.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* The loader looks after each part if somebody still needs the picture. */
#define PART_SIZE 4096

#define ALIGNMENT MAX(LV_DRAW_BUF_ALIGN, sizeof(void *))

/* What the heap needs for itself, so that pictures as large as the budget fit */
#define HEAP_OVERHEAD (256 + CONFIG_REINS_ASSETS_COUNT * (ALIGNMENT + 16))

/*
 * Results of loading a picture, apart from 0 and the negative errors of the file system. They are
 * positive, so that no file system can return them.
 */
enum {
	/* It has to wait until the other page closes. */
	LOAD_WAIT = 1,
	/* Nobody needs it any more. */
	LOAD_CANCELLED,
	/* There is not enough memory, and the log says why. */
	LOAD_TOO_LARGE,
};

enum state {
	ASSET_EMPTY,
	ASSET_WANTED,
	ASSET_LOADING,
	ASSET_WAITING,
	ASSET_LOADED,
	ASSET_FAILED,
};

struct slot {
	const struct reins_asset *asset;
	/** Open pages that use it, there are never more than two */
	const struct reins_lvgl_window *users[2];
	enum state state;
	/** The larger, the later was it in use */
	uint32_t last_use;
	lv_image_dsc_t image;
};

/* One more, because the loader needs a moment to let go of a picture that nobody needs any more. */
static struct slot slots[CONFIG_REINS_ASSETS_COUNT + 1];
static uint32_t uses;

/* Set if nobody needs the picture any more that the loader is reading */
static atomic_t cancelled;

static K_HEAP_DEFINE(heap, CONFIG_REINS_ASSETS_BUDGET + HEAP_OVERHEAD);
static K_SEM_DEFINE(wake, 0, 1);

/*
 * Table
 */

static bool is_used(const struct slot *slot)
{
	return slot->users[0] != NULL || slot->users[1] != NULL;
}

static bool is_used_by(const struct slot *slot, const struct reins_lvgl_window *window)
{
	return window != NULL && (slot->users[0] == window || slot->users[1] == window);
}

static struct slot *find(const struct reins_asset *asset)
{
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state != ASSET_EMPTY && slot->asset == asset) {
			return slot;
		}
	}

	return NULL;
}

static void clear(struct slot *slot)
{
	if (slot->image.data != NULL) {
		lv_image_cache_drop(&slot->image);
		k_heap_free(&heap, (void *)slot->image.data);
	}
	*slot = (struct slot){0};
}

/* Free the picture that nobody has used for the longest time. */
static struct slot *evict(void)
{
	struct slot *oldest = NULL;

	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state == ASSET_LOADED && !is_used(slot) &&
		    (oldest == NULL || slot->last_use < oldest->last_use)) {
			oldest = slot;
		}
	}
	if (oldest != NULL) {
		LOG_DBG("Asset %s makes room", oldest->asset->name);
		clear(oldest);
	}

	return oldest;
}

static struct slot *get_empty(void)
{
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state == ASSET_EMPTY) {
			return slot;
		}
	}

	return evict();
}

/* Is there a picture that goes when the other page closes? */
static bool other_page_has_memory(const struct slot *waiting)
{
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state == ASSET_LOADED && is_used(slot) &&
		    !is_used_by(slot, waiting->users[0]) && !is_used_by(slot, waiting->users[1])) {
			return true;
		}
	}

	return false;
}

/*
 * Functions for the backend, with the lock of LVGL
 */

static void use(const struct reins_asset *asset, const struct reins_lvgl_window *window)
{
	struct slot *slot = find(asset);

	if (slot == NULL) {
		slot = get_empty();
		if (slot == NULL) {
			LOG_ERR("No place for the asset %s, see CONFIG_REINS_ASSETS_COUNT",
				asset->name);
			return;
		}
		slot->asset = asset;
		slot->state = ASSET_WANTED;
	} else if (slot->state == ASSET_LOADING) {
		/* The page is open again before the loader has noticed that it was closed. */
		(void)atomic_clear(&cancelled);
	} else if (slot->state == ASSET_FAILED && !is_used_by(slot, window)) {
		/* The file can be there now. */
		slot->state = ASSET_WANTED;
	}

	if (!is_used_by(slot, window)) {
		slot->users[slot->users[0] == NULL ? 0 : 1] = window;
	}
}

void reins_lvgl_assets_open(const struct reins_lvgl_window *window, const struct reins_page *page)
{
	for (const struct reins_asset *const *it = page->assets; it != NULL && *it != NULL; it++) {
		use(*it, window);
	}
	k_sem_give(&wake);
}

void reins_lvgl_assets_close(const struct reins_lvgl_window *window)
{
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (is_used_by(slot, window)) {
			slot->users[slot->users[0] == window ? 0 : 1] = NULL;
			slot->last_use = ++uses;
			if (!is_used(slot) && slot->state == ASSET_LOADING) {
				(void)atomic_set(&cancelled, true);
			} else if (!is_used(slot) && slot->state != ASSET_LOADED) {
				clear(slot);
			}
		}
		/* There can be more memory now. */
		if (slot->state == ASSET_WAITING) {
			slot->state = ASSET_WANTED;
		}
	}
	k_sem_give(&wake);
}

const void *reins_lvgl_asset_image(const struct reins_asset *asset)
{
	const struct slot *slot = find(asset);

	return slot != NULL && slot->state == ASSET_LOADED ? &slot->image : NULL;
}

bool reins_lvgl_assets_are_loading(void)
{
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state == ASSET_WANTED || slot->state == ASSET_LOADING ||
		    slot->state == ASSET_WAITING) {
			return true;
		}
	}

	return false;
}

size_t reins_lvgl_assets_size(void)
{
	size_t size = 0;

	ARRAY_FOR_EACH_PTR(slots, slot) {
		size += slot->image.data != NULL ? slot->image.data_size : 0;
	}

	return size;
}

/*
 * Loader
 */

/* Read exactly this much. */
static int read_all(struct fs_file_t *file, void *data, size_t size)
{
	ssize_t ret = fs_read(file, data, size);

	if (ret < 0) {
		return (int)ret;
	}

	return (size_t)ret == size ? 0 : -EBADMSG;
}

/* Read the header, and check that the rest of the file is exactly the picture. */
static int read_header(struct fs_file_t *file, lv_image_dsc_t *image)
{
	lv_image_header_t *header = &image->header;
	uint64_t size;
	off_t end;
	int ret;

	ret = read_all(file, header, sizeof(*header));
	if (ret != 0) {
		return ret;
	}
	if (header->magic != LV_IMAGE_HEADER_MAGIC || header->flags != 0 || header->w == 0 ||
	    header->h == 0 || header->stride < header->w * 2U || header->stride % 2 != 0) {
		return -EBADMSG;
	}

	size = (uint64_t)header->stride * header->h;
	if (header->cf == LV_COLOR_FORMAT_RGB565A8) {
		/* One more byte for each pixel says how transparent it is. */
		size += size / 2;
	} else if (header->cf != LV_COLOR_FORMAT_RGB565) {
		return -EBADMSG;
	}

	ret = fs_seek(file, 0, FS_SEEK_END);
	end = ret == 0 ? fs_tell(file) : ret;
	if (end < 0) {
		return (int)end;
	}
	if ((uint64_t)end != sizeof(*header) + size || size > UINT32_MAX) {
		return -EBADMSG;
	}
	image->data_size = (uint32_t)size;

	return fs_seek(file, sizeof(*header), FS_SEEK_SET);
}

/* Get the memory for a picture. Older ones that nobody uses have to go for that. */
static int get_memory(struct slot *slot, const lv_image_dsc_t *image)
{
	void *data;

	if (image->data_size > CONFIG_REINS_ASSETS_BUDGET) {
		LOG_ERR("The asset %s needs %u bytes, see CONFIG_REINS_ASSETS_BUDGET",
			slot->asset->name, (unsigned int)image->data_size);
		return LOAD_TOO_LARGE;
	}

	do {
		data = k_heap_aligned_alloc(&heap, ALIGNMENT, image->data_size, K_NO_WAIT);
	} while (data == NULL && evict() != NULL);
	if (data == NULL) {
		if (other_page_has_memory(slot)) {
			return LOAD_WAIT;
		}
		LOG_ERR("The asset %s has no space next to the others of its page, see "
			"CONFIG_REINS_ASSETS_BUDGET",
			slot->asset->name);
		return LOAD_TOO_LARGE;
	}
	slot->image = *image;
	slot->image.data = data;

	return 0;
}

static int read_picture(struct fs_file_t *file, const lv_image_dsc_t *image)
{
	uint8_t *data = (uint8_t *)image->data;

	for (size_t done = 0; done < image->data_size; done += PART_SIZE) {
		int ret;

		if (atomic_get(&cancelled)) {
			return LOAD_CANCELLED;
		}
		ret = read_all(file, data + done, MIN(image->data_size - done, PART_SIZE));
		if (ret != 0) {
			return ret;
		}
	}

	return 0;
}

static int read_file(struct slot *slot, struct fs_file_t *file)
{
	lv_image_dsc_t image = {0};
	int ret = read_header(file, &image);

	if (ret != 0) {
		return ret;
	}

	lvgl_lock();
	ret = is_used(slot) ? get_memory(slot, &image) : LOAD_CANCELLED;
	lvgl_unlock();

	/* Until it is loaded, only the loader touches the picture of this slot. */
	return ret == 0 ? read_picture(file, &slot->image) : ret;
}

static int load_asset(struct slot *slot)
{
	/* Only the loader needs it, and it loads one file at a time. */
	static char path[CONFIG_REINS_ASSETS_PATH_SIZE];
	struct fs_file_t file;
	int ret;

	ret = snprintk(path, sizeof(path), "%s/%s.bin", CONFIG_REINS_ASSETS_PATH,
		       slot->asset->name);
	if (ret >= (int)sizeof(path)) {
		LOG_ERR("The path of the asset %s is longer than CONFIG_REINS_ASSETS_PATH_SIZE",
			slot->asset->name);
		return -ENAMETOOLONG;
	}

	fs_file_t_init(&file);
	ret = fs_open(&file, path, FS_O_READ);
	if (ret == 0) {
		ret = read_file(slot, &file);
		(void)fs_close(&file);
	}
	if (ret == -EBADMSG) {
		LOG_ERR("%s is damaged, or not a picture for Reins", path);
	} else if (ret < 0) {
		LOG_ERR("The asset %s does not load (%d)", path, ret);
	}

	return ret;
}

/* Put the result in the table. */
static void finish(struct slot *slot, int ret)
{
	const struct reins_asset *asset = slot->asset;
	void *data = (void *)slot->image.data;

	if (ret == 0) {
		slot->state = ASSET_LOADED;
		LOG_DBG("Asset %s is loaded", asset->name);
		ARRAY_FOR_EACH(slot->users, i) {
			if (slot->users[i] != NULL) {
				reins_lvgl_asset_ready(slot->users[i], asset);
			}
		}
		return;
	}

	if (data != NULL) {
		k_heap_free(&heap, data);
		slot->image = (lv_image_dsc_t){0};
	}
	if (!is_used(slot)) {
		clear(slot);
	} else if (ret == LOAD_CANCELLED) {
		/* Somebody needs it again. */
		slot->state = ASSET_WANTED;
	} else if (ret == LOAD_WAIT && other_page_has_memory(slot)) {
		slot->state = ASSET_WAITING;
	} else if (ret == LOAD_WAIT) {
		/* The other page has closed in the meantime. */
		slot->state = ASSET_WANTED;
	} else {
		slot->state = ASSET_FAILED;
	}
}

static struct slot *take_wanted(void)
{
	/*
	 * If a picture waits for memory, a smaller one must not take a place in the middle of it.
	 * The end of the wait starts the loader again.
	 */
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state == ASSET_WAITING) {
			return NULL;
		}
	}

	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (slot->state == ASSET_WANTED) {
			slot->state = ASSET_LOADING;
			(void)atomic_clear(&cancelled);
			return slot;
		}
	}

	return NULL;
}

static void loader(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		struct slot *slot;

		k_sem_take(&wake, K_FOREVER);
		lvgl_lock();
		while ((slot = take_wanted()) != NULL) {
			int ret;

			lvgl_unlock();
			ret = load_asset(slot);
			lvgl_lock();
			finish(slot, ret);
		}
		lvgl_unlock();
	}
}

K_THREAD_DEFINE(reins_asset_loader, CONFIG_REINS_ASSETS_STACK_SIZE, loader, NULL, NULL, NULL,
		K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);
