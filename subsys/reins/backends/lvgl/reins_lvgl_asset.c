/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Large pictures of pages. LVGL draws them directly from flash.
 *
 * A background is not a widget, but a part of the container, so it does not need a place in the
 * layout, and it moves with the page. The user has to read the texts in front of it. So LVGL draws
 * the picture almost transparent over the color of the background. This looks the same as a layer
 * in that color over the picture, but needs no memory.
 */

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <bridle/reins/asset.h>
#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* An asset that the page does not name would be missing as soon as it comes from a file. */
static bool is_usable(const struct reins_page *page, const struct reins_asset *asset)
{
	for (const struct reins_asset *const *it = page->assets; it != NULL && *it != NULL; it++) {
		if (*it != asset) {
			continue;
		}
		if (asset->image == NULL) {
			LOG_DBG("The asset %s has no picture", asset->name);
			return false;
		}
		return true;
	}

	LOG_ERR("Page %s/%s does not name the asset %s", page->app->name, page->name, asset->name);

	return false;
}

void reins_lvgl_set_background(const struct reins_page_context *ctx,
			       const struct reins_asset *asset)
{
	lv_obj_t *container = reins_lvgl_container(ctx);

	if (!is_usable(ctx->page, asset)) {
		return;
	}
	lv_obj_set_style_bg_image_opa(container, reins_lvgl_picture_opa(), 0);
	lv_obj_set_style_bg_image_src(container, asset->image, 0);
}

void reins_lvgl_set_asset(const struct reins_page_context *ctx, lv_obj_t *image,
			  const struct reins_asset *asset)
{
	if (is_usable(ctx->page, asset)) {
		lv_image_set_src(image, asset->image);
	}
}
