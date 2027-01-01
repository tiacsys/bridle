/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* An app for a backend that draws nothing, and so cannot tell whether a text fits */

#include <zephyr/sys/util.h>

#include <bridle/reins/reins.h>

REINS_TEXT_DEFINE(trouble_title, "Trouble");

static int empty_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

REINS_APP_DEFINE(trouble, &trouble_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(trouble, main, &trouble_title, struct reins_no_state, .open = empty_open);
REINS_PAGE_DEFINE(trouble, other, &trouble_title, struct reins_no_state, .open = empty_open);
