/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The gallery shows all elements of Reins in the theme of the product. It is for developers,
 * and an ordinary app: it only uses the public API.
 */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

LOG_MODULE_REGISTER(reins_app_gallery, CONFIG_REINS_APP_GALLERY_LOG_LEVEL);

REINS_TEXT_DEFINE(gallery_title, "Gallery");

/* In the order of the list. The other files of the gallery define these pages. */
static const char *const pages[] = {
	"gallery/colors", "gallery/fonts",   "gallery/spaces", "gallery/widgets", "gallery/buckles",
	"gallery/list",   "gallery/content", "gallery/plain",  "gallery/dialogs", "gallery/effects",
};

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	ARRAY_FOR_EACH(pages, i) {
		const struct reins_page *page = reins_page_find(pages[i]);
		const struct buckle_row row = {
			.id = page->name,
			.title_id = page->title,
			.page = pages[i],
		};

		if (buckle_list_add(list, &row) == NULL) {
			return -ENOMEM;
		}
	}

	return 0;
}

REINS_APP_DEFINE(gallery, &gallery_title, "main", struct reins_no_state,
		 .order = CONFIG_REINS_APP_GALLERY_ORDER,
		 .hidden = IS_ENABLED(CONFIG_REINS_APP_GALLERY_HIDDEN), .icon = &icon_design_ideas);

REINS_PAGE_DEFINE(gallery, main, &gallery_title, struct reins_no_state, .open = main_open);
