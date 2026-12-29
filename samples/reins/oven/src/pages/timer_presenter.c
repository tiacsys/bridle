/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/reins.h>

#include "timer_presenter.h"

LOG_MODULE_DECLARE(oven_app, CONFIG_OVEN_LOG_LEVEL);

REINS_TEXT_DEFINE(stop_title, "Stop baking?");
REINS_TEXT_DEFINE(stop_text, "The oven forgets the time that is left.");
REINS_TEXT_DEFINE(stop_yes, "Stop");
REINS_TEXT_DEFINE(stop_no, "Go on");
REINS_TEXT_DEFINE(oven_start, "Start", "button that starts to bake");
REINS_TEXT_DEFINE(oven_stop, "Stop", "button that stops to bake");

void timer_presenter_init(struct timer_presenter *presenter, struct timer_view *view,
			  const struct reins_page_context *ctx)
{
	struct oven *oven = REINS_APP_STATE(oven, ctx);

	*presenter = (struct timer_presenter){
		.view = view,
		.ctx = ctx,
		.oven = oven,
		.old_minutes = oven->minutes,
	};
	timer_view_show_minutes(view, oven->minutes);
	timer_view_show_button(view, &oven_start);
}

void timer_presenter_update(struct timer_presenter *presenter, const struct baking_status *status)
{
	presenter->baking = status->left > 0;
	timer_view_show_button(presenter->view, presenter->baking ? &oven_stop : &oven_start);
	if (!presenter->baking && presenter->question > 0) {
		/* The baking time has run out, so there is nothing to ask any more. */
		(void)reins_dialog_close(presenter->question);
	}
}

void timer_presenter_set_minutes(struct timer_presenter *presenter, int minutes)
{
	oven_set_minutes(presenter->oven, minutes);
	timer_view_show_minutes(presenter->view, presenter->oven->minutes);
}

static void step_minutes(struct timer_presenter *presenter, bool longer)
{
	oven_step_minutes(presenter->oven, longer);
	timer_view_show_minutes(presenter->view, presenter->oven->minutes);
}

void timer_presenter_shorter(struct timer_presenter *presenter)
{
	step_minutes(presenter, false);
}

void timer_presenter_longer(struct timer_presenter *presenter)
{
	step_minutes(presenter, true);
}

/* [confirm] */
static void stop_answered(int answer, void *user_data)
{
	struct timer_presenter *presenter = user_data;

	presenter->question = 0;
	if (answer == REINS_DIALOG_YES) {
		baking_stop();
	}
}

/* The dialog belongs to the page: it closes if the cook leaves the page. */
static void ask_to_stop(struct timer_presenter *presenter)
{
	const struct reins_dialog question = {
		.kind = REINS_DIALOG_CONFIRM,
		.title_id = &stop_title,
		.text_id = &stop_text,
		.yes_id = &stop_yes,
		.no_id = &stop_no,
		.answered = stop_answered,
		.user_data = presenter,
	};
	int ret = reins_dialog_open(presenter->ctx, &question);

	if (ret < 0) {
		LOG_WRN("No question (%d)", ret);
		return;
	}
	presenter->question = ret;
}
/* [confirm] */

void timer_presenter_start_or_stop(struct timer_presenter *presenter)
{
	if (presenter->baking) {
		LOG_INF("Button Stop");
		ask_to_stop(presenter);
	} else {
		LOG_INF("Button Start");
		baking_start(presenter->oven->minutes);
		reins_back();
	}
}

void timer_presenter_back(struct timer_presenter *presenter)
{
	ARG_UNUSED(presenter);

	LOG_INF("Button Back");
	reins_back();
}

/* Only here, because the user can end the change in many ways: with select, back or home. */
void timer_presenter_close(struct timer_presenter *presenter)
{
	if (presenter->oven->minutes != presenter->old_minutes) {
		LOG_INF("Baking time %d min", presenter->oven->minutes);
	}
}
