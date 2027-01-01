/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One dialog of each kind, as a page opens them. The page shows the answer.
 */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "gallery.h"

LOG_MODULE_DECLARE(reins_app_gallery, CONFIG_REINS_APP_GALLERY_LOG_LEVEL);

struct dialogs_page {
	const struct reins_page_context *ctx;
	/* The row that shows the last answer */
	lv_obj_t *answer;
};

REINS_TEXT_DEFINE(gallery_dialogs, "Dialogs");
REINS_TEXT_DEFINE(gallery_message, "Message");
REINS_TEXT_DEFINE(gallery_message_text, "The bread is done.");
REINS_TEXT_DEFINE(gallery_confirm, "Confirm");
REINS_TEXT_DEFINE(gallery_confirm_text,
		  "Do you want to stop now? The bread is not done yet, and the oven gets cold.");
REINS_TEXT_DEFINE(gallery_choice, "Choice");
REINS_TEXT_DEFINE(gallery_choice_title, "What is in the oven?");
REINS_TEXT_DEFINE(gallery_nothing, "Nothing");
REINS_TEXT_DEFINE(gallery_bread, "Bread");
REINS_TEXT_DEFINE(gallery_pizza, "Pizza");
REINS_TEXT_DEFINE(gallery_cake, "Cake");
REINS_TEXT_DEFINE(gallery_answer, "Answer");
REINS_TEXT_DEFINE(gallery_cancelled, "Cancelled");
REINS_TEXT_DEFINE(gallery_yes, "Yes");
REINS_TEXT_DEFINE(gallery_no, "No");
REINS_TEXT_DEFINE(gallery_ok, "OK");

static const struct reins_text *const choices[] = {
	&gallery_nothing,
	&gallery_bread,
	&gallery_pizza,
	&gallery_cake,
};

/* Reins keeps the pointer, so this stays valid. */
static const char *answers[ARRAY_SIZE(choices)];

static void show(struct dialogs_page *page, const struct reins_text *answer)
{
	/* If there is no memory, the row keeps the old answer. */
	(void)buckle_list_set_value(page->answer, reins_text(answer));
}

static void message_answered(int answer, void *user_data)
{
	show(user_data, answer == REINS_DIALOG_OK ? &gallery_ok : &gallery_cancelled);
}

static void confirm_answered(int answer, void *user_data)
{
	if (answer == REINS_DIALOG_CANCELLED) {
		show(user_data, &gallery_cancelled);
	} else {
		show(user_data, answer == REINS_DIALOG_YES ? &gallery_yes : &gallery_no);
	}
}

static void choice_answered(int answer, void *user_data)
{
	show(user_data, answer == REINS_DIALOG_CANCELLED ? &gallery_cancelled : choices[answer]);
}

static void open(struct dialogs_page *page, const struct reins_dialog *dialog)
{
	int ret = reins_dialog_open(page->ctx, dialog);

	if (ret < 0) {
		LOG_WRN("No dialog (%d)", ret);
	}
}

static void open_message(lv_event_t *event)
{
	struct dialogs_page *page = lv_event_get_user_data(event);

	open(page, &(const struct reins_dialog){
			   .kind = REINS_DIALOG_MESSAGE,
			   .title = reins_text(&gallery_message),
			   .text = reins_text(&gallery_message_text),
			   .answered = message_answered,
			   .user_data = page,
		   });
}

static void open_confirm(lv_event_t *event)
{
	struct dialogs_page *page = lv_event_get_user_data(event);

	open(page, &(const struct reins_dialog){
			   .kind = REINS_DIALOG_CONFIRM,
			   .title = reins_text(&gallery_confirm),
			   .text = reins_text(&gallery_confirm_text),
			   .answered = confirm_answered,
			   .user_data = page,
		   });
}

static void open_choice(lv_event_t *event)
{
	struct dialogs_page *page = lv_event_get_user_data(event);

	ARRAY_FOR_EACH(choices, i) {
		answers[i] = reins_text(choices[i]);
	}
	open(page, &(const struct reins_dialog){
			   .kind = REINS_DIALOG_CHOICE,
			   .title = reins_text(&gallery_choice_title),
			   .answers = answers,
			   .answer_count = ARRAY_SIZE(answers),
			   .answered = choice_answered,
			   .user_data = page,
		   });
}

static int dialogs_open(struct reins_page_context *ctx)
{
	static const struct {
		const char *id;
		const struct reins_text *title;
		lv_event_cb_t clicked;
	} kinds[] = {
		{"message", &gallery_message, open_message},
		{"confirm", &gallery_confirm, open_confirm},
		{"choice", &gallery_choice, open_choice},
	};
	struct dialogs_page *page = ctx->state;
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}
	page->ctx = ctx;

	ARRAY_FOR_EACH_PTR(kinds, kind) {
		const struct buckle_row row = {
			.id = kind->id,
			.title = reins_text(kind->title),
			.clicked = kind->clicked,
			.user_data = page,
		};

		if (buckle_list_add(list, &row) == NULL) {
			return -ENOMEM;
		}
	}

	page->answer = buckle_list_add(list, &(const struct buckle_row){
						     .id = "answer",
						     .title = reins_text(&gallery_answer),
						     .value = "-",
					     });

	return page->answer != NULL ? 0 : -ENOMEM;
}

REINS_PAGE_DEFINE(gallery, dialogs, &gallery_dialogs, struct dialogs_page, .open = dialogs_open);
