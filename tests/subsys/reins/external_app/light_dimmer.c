/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <garage/garage.h>

/* Another version of the page garage/light, see Kconfig */

REINS_TEXT_DEFINE(garage_light_title, "Dimmer");

static int light_open(struct reins_page_context *ctx)
{
	struct garage *garage = REINS_APP_STATE(garage, ctx);

	/* One lamp more each time, after the last one all are off */
	garage->lamps = (garage->lamps + 1) % 4;

	return 0;
}

REINS_PAGE_DEFINE(garage, light, &garage_light_title, struct reins_no_state, .open = light_open);
