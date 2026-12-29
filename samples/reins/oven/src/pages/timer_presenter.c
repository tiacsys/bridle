/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/sys/util.h>

#include "timer_presenter.h"

void timer_presenter_init(struct timer_presenter *presenter, struct timer_view *view,
			  const struct reins_page_context *ctx)
{
	ARG_UNUSED(presenter);
	ARG_UNUSED(view);
	ARG_UNUSED(ctx);
}

void timer_presenter_update(struct timer_presenter *presenter, const struct baking_status *status)
{
	ARG_UNUSED(presenter);
	ARG_UNUSED(status);
}

void timer_presenter_set_minutes(struct timer_presenter *presenter, int minutes)
{
	ARG_UNUSED(presenter);
	ARG_UNUSED(minutes);
}

void timer_presenter_start_or_stop(struct timer_presenter *presenter)
{
	ARG_UNUSED(presenter);
}

void timer_presenter_back(struct timer_presenter *presenter)
{
	ARG_UNUSED(presenter);
}

void timer_presenter_close(struct timer_presenter *presenter)
{
	ARG_UNUSED(presenter);
}
