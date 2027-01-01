/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The effects that the image contains. Those of dialogs are the ones of Chestnut. An effect is an
 * option of the build, so a row can only show it, or say that it is off.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "gallery.h"

LOG_MODULE_DECLARE(reins_app_gallery, CONFIG_REINS_APP_GALLERY_LOG_LEVEL);

#define BAR_START 20
#define BAR_STEP  60

REINS_TEXT_DEFINE(gallery_effects, "Effects");
REINS_TEXT_DEFINE(gallery_shadow, "Dialog with a shadow");
REINS_TEXT_DEFINE(gallery_translucent, "Dialog with a translucent box");
REINS_TEXT_DEFINE(gallery_blur, "Dialog above a blurred page");
REINS_TEXT_DEFINE(gallery_roll, "Long texts move to their end and back", "has to be too long");
REINS_TEXT_DEFINE(gallery_bar, "Bar");
REINS_TEXT_DEFINE(gallery_picture, "Picture behind a page");
REINS_TEXT_DEFINE(gallery_effect_on, "On", "value in a row of a list, short");
REINS_TEXT_DEFINE(gallery_effect_off, "Off", "value in a row of a list, short");
REINS_TEXT_DEFINE(gallery_effect_dialog, "Dialog");
REINS_TEXT_DEFINE(gallery_effect_dialog_text, "This dialog has all effects that are on.");
REINS_TEXT_DEFINE(gallery_bar_less, "Less");
REINS_TEXT_DEFINE(gallery_bar_more, "More");

static void open_dialog(lv_event_t *event)
{
	const struct reins_page_context *ctx = lv_event_get_user_data(event);
	int ret = reins_dialog_open(ctx, &(const struct reins_dialog){
						 .kind = REINS_DIALOG_MESSAGE,
						 .title_id = &gallery_effect_dialog,
						 .text_id = &gallery_effect_dialog_text,
					 });

	if (ret < 0) {
		LOG_WRN("No dialog (%d)", ret);
	}
}

static int effects_open(struct reins_page_context *ctx)
{
	static const struct {
		const char *id;
		const struct reins_text *title;
		bool on;
		/* What shows the effect. Without both, the row itself does. */
		lv_event_cb_t clicked;
		const char *page;
	} effects[] = {
		{
			.id = "roll",
			.title = &gallery_roll,
			.on = IS_ENABLED(CONFIG_REINS_LVGL_TEXT_ROLL),
		},
		{
			.id = "translucent",
			.title = &gallery_translucent,
			.on = IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_TRANSLUCENT),
			.clicked = open_dialog,
		},
		{
			.id = "shadow",
			.title = &gallery_shadow,
			.on = IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_SHADOW),
			.clicked = open_dialog,
		},
		{
			.id = "blur",
			.title = &gallery_blur,
			.on = IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR),
			.clicked = open_dialog,
		},
		{
			.id = "bar",
			.title = &gallery_bar,
			.on = IS_ENABLED(CONFIG_REINS_LVGL_BAR_GLIDE),
			.page = "gallery/bar",
		},
		{
			.id = "picture",
			.title = &gallery_picture,
			.on = IS_ENABLED(CONFIG_REINS_ASSETS),
			.page = "gallery/morning",
		},
	};
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	ARRAY_FOR_EACH_PTR(effects, effect) {
		const struct buckle_row description = {
			.id = effect->id,
			.title_id = effect->title,
			.value_id = effect->on ? &gallery_effect_on : &gallery_effect_off,
			.clicked = effect->on ? effect->clicked : NULL,
			.page = effect->on ? effect->page : NULL,
			.user_data = ctx,
		};
		lv_obj_t *row = buckle_list_add(list, &description);

		if (row == NULL) {
			return -ENOMEM;
		}
		lv_obj_set_disabled(row, !effect->on);
	}

	return 0;
}

struct bar_page {
	lv_obj_t *bar;
};

static void change(lv_event_t *event, int32_t step)
{
	const struct bar_page *page = lv_event_get_user_data(event);

	/* The theme decides if the bar jumps or glides. */
	lv_bar_set_value(page->bar, lv_bar_get_value(page->bar) + step, LV_ANIM_OFF);
}

static void less(lv_event_t *event)
{
	change(event, -BAR_STEP);
}

static void more(lv_event_t *event)
{
	change(event, BAR_STEP);
}

static int bar_open(struct reins_page_context *ctx)
{
	struct bar_page *page = ctx->state;
	const struct buckle_button buttons[] = {
		{
			.id = "less",
			.title_id = &gallery_bar_less,
			.clicked = less,
			.user_data = page,
		},
		{
			.id = "more",
			.title_id = &gallery_bar_more,
			.clicked = more,
			.user_data = page,
		},
	};
	lv_obj_t *content = reins_layout_content(ctx, buttons, ARRAY_SIZE(buttons));

	if (content == NULL || !reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
		return -ENOMEM;
	}

	page->bar = lv_bar_create(content);
	if (page->bar == NULL) {
		return -ENOMEM;
	}
	lv_obj_set_width(page->bar, LV_PCT(80));
	lv_obj_center(page->bar);
	lv_bar_set_value(page->bar, BAR_START, LV_ANIM_OFF);
	reins_lvgl_set_id(page->bar, "bar");

	return 0;
}

REINS_PAGE_DEFINE(gallery, effects, &gallery_effects, struct reins_no_state, .open = effects_open);
REINS_PAGE_DEFINE(gallery, bar, &gallery_bar, struct bar_page, .open = bar_open);
