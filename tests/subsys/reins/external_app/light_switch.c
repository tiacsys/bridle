/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <garage/garage.h>

/* The default version of the page garage/light, see Kconfig */

REINS_TEXT_DEFINE(garage_light_title, "Light switch");

static int light_open(struct reins_page_context *ctx)
{
	struct garage *garage = REINS_APP_STATE(garage, ctx);

	garage->lamps = garage->lamps > 0 ? 0 : GARAGE_LAMPS_AT_START;

	return 0;
}

REINS_PAGE_DEFINE(garage, light, &garage_light_title, struct reins_no_state, .open = light_open);
