/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Large pictures of pages. LVGL draws them directly from flash, or from RAM if they come from
 * files. Then a picture can be ready after the page has opened, and the widgets wait for an event.
 *
 * A background is not a widget, but a part of the container, so it does not need a place in the
 * layout, and it moves with the page. The user has to read the texts in front of it. So LVGL draws
 * the picture almost transparent over the color of the background. This looks the same as a layer
 * in that color over the picture, but needs no memory.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <bridle/reins/asset.h>
#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* An asset that the page does not name would never load, so this is also an error in flash. */
static bool is_named(const struct reins_page *page, const struct reins_asset *asset)
{
	for (const struct reins_asset *const *it = page->assets; it != NULL && *it != NULL; it++) {
		if (*it == asset) {
			return true;
		}
	}

	LOG_ERR("Page %s/%s does not name the asset %s", page->app->name, page->name, asset->name);

	return false;
}

static void show_background(lv_obj_t *container, const void *picture)
{
	lv_obj_set_style_bg_image_opa(container, reins_lvgl_picture_opa(), 0);
	lv_obj_set_style_bg_image_src(container, picture, 0);
}

#ifdef CONFIG_REINS_ASSETS_FILES

/* The parameter of the event is the asset that has become ready. */
static uint32_t ready_event;

static void set_opa(void *obj, int32_t opa)
{
	lv_obj_set_style_bg_image_opa(obj, (lv_opa_t)opa, 0);
}

static void background_ready(lv_event_t *event)
{
	const struct reins_asset *asset = lv_event_get_user_data(event);
	lv_obj_t *container = lv_event_get_current_target_obj(event);
	lv_anim_t anim;

	if (lv_event_get_param(event) != asset) {
		return;
	}
	show_background(container, reins_lvgl_asset_image(asset));
	if (CONFIG_REINS_ASSETS_FADE == 0) {
		return;
	}

	/* If there is no memory for the animation, the picture is simply there. */
	lv_anim_init(&anim);
	lv_anim_set_var(&anim, container);
	lv_anim_set_exec_cb(&anim, set_opa);
	lv_anim_set_values(&anim, 0, reins_lvgl_picture_opa());
	lv_anim_set_duration(&anim, CONFIG_REINS_ASSETS_FADE);
	(void)lv_anim_start(&anim);
}

static void image_ready(lv_event_t *event)
{
	const struct reins_asset *asset = lv_event_get_user_data(event);

	if (lv_event_get_param(event) == asset) {
		lv_image_set_src(lv_event_get_current_target_obj(event),
				 reins_lvgl_asset_image(asset));
	}
}

/* Get the picture, or an event as soon as it is ready. */
static const void *picture_of(const struct reins_asset *asset, lv_obj_t *obj, lv_event_cb_t ready)
{
	const void *picture = reins_lvgl_asset_image(asset);

	lv_obj_remove_event_cb(obj, ready);
	if (picture == NULL) {
		if (ready_event == 0) {
			ready_event = lv_event_register_id();
		}
		lv_obj_add_event_cb(obj, ready, (lv_event_code_t)ready_event, (void *)asset);
	}

	return picture;
}

void reins_lvgl_asset_ready(const struct reins_lvgl_window *window, const struct reins_asset *asset)
{
	if (ready_event == 0) {
		return;
	}
	for (lv_obj_t *obj = window->obj; obj != NULL;
	     obj = reins_lvgl_next_in_tree(obj, window->obj)) {
		lv_obj_send_event(obj, (lv_event_code_t)ready_event, (void *)asset);
	}
}

#else

#define background_ready NULL
#define image_ready      NULL

static const void *picture_of(const struct reins_asset *asset, lv_obj_t *obj, lv_event_cb_t ready)
{
	ARG_UNUSED(obj);
	ARG_UNUSED(ready);

	return asset->image;
}

#endif /* CONFIG_REINS_ASSETS_FILES */

void reins_lvgl_set_background(const struct reins_page_context *ctx,
			       const struct reins_asset *asset)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	const void *picture;

	if (!is_named(ctx->page, asset)) {
		return;
	}
	picture = picture_of(asset, container, background_ready);
	if (picture != NULL) {
		show_background(container, picture);
	}
}

void reins_lvgl_set_asset(const struct reins_page_context *ctx, lv_obj_t *image,
			  const struct reins_asset *asset)
{
	const void *picture;

	if (!is_named(ctx->page, asset)) {
		return;
	}
	picture = picture_of(asset, image, image_ready);
	if (picture != NULL) {
		lv_image_set_src(image, picture);
	}
}
