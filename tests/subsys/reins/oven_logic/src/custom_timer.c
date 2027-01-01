/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * A timer page of the product, which CONFIG_OVEN_PAGE_TIMER_CUSTOM asks for. It uses the presenter
 * of the oven, and only records what the presenter says.
 */

#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>

#include <bridle/reins/reins.h>

#include "custom_timer.h"
#include "oven_app.h"
#include "service/baking.h"

struct timer_view custom_timer_view;
int custom_timer_wanted;

void timer_view_show_minutes(struct timer_view *v, int minutes)
{
	v->minutes = minutes;
}

void timer_view_show_button(struct timer_view *v, const struct reins_text *text)
{
	v->button = text;
}

static int timer_open(struct reins_page_context *ctx)
{
	custom_timer_view = (struct timer_view){0};
	timer_presenter_init(ctx->state, &custom_timer_view, ctx);

	return 0;
}

static int timer_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct baking_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret == 0) {
		timer_presenter_update(ctx->state, &status);
	}

	return ret;
}

/* The presenter runs on the UI thread, as in the sample. So actions stand for the widgets. */
static bool timer_action(struct reins_page_context *ctx, reins_action_t action)
{
	switch (action) {
	case REINS_ACTION_SELECT:
		timer_presenter_start_or_stop(ctx->state);
		return true;
	case REINS_ACTION_NEXT:
		timer_presenter_set_minutes(ctx->state, custom_timer_wanted);
		return true;
	case REINS_ACTION_LEFT:
		timer_presenter_shorter(ctx->state);
		return true;
	case REINS_ACTION_RIGHT:
		timer_presenter_longer(ctx->state);
		return true;
	case REINS_ACTION_PREVIOUS:
		timer_presenter_back(ctx->state);
		return true;
	default:
		return false;
	}
}

static void timer_close(struct reins_page_context *ctx)
{
	timer_presenter_close(ctx->state);
}

REINS_PAGE_DEFINE(oven, timer, &timer_title, struct timer_presenter, .open = timer_open,
		  .update = timer_update, .action = timer_action, .close = timer_close);
REINS_PAGE_WATCH(oven, timer, baking_channel);
