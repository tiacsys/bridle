/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/sys/util.h>

#include "timer_presenter.h"

void timer_view_show_minutes(struct timer_view *view, int minutes)
{
	ARG_UNUSED(view);
	ARG_UNUSED(minutes);
}

void timer_view_show_button(struct timer_view *view, const struct reins_text *text)
{
	ARG_UNUSED(view);
	ARG_UNUSED(text);
}

static int timer_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return -ENOSYS;
}

REINS_PAGE_DEFINE(oven, timer, &timer_title, struct reins_no_state, .open = timer_open);
