/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <garage/actions.h>
#include <garage/garage.h>

LOG_MODULE_REGISTER(garage, CONFIG_GARAGE_LOG_LEVEL);

REINS_TEXT_DEFINE(garage_title, "Garage");

REINS_ACTION_DEFINE(garage_door, GARAGE_ACTION_DOOR);

static int garage_door_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

static void garage_init(void *state)
{
	struct garage *garage = state;

	garage->lamps = GARAGE_LAMPS_AT_START;
}

REINS_APP_DEFINE(garage, &garage_title, "door", struct garage, .order = CONFIG_GARAGE_ORDER,
		 .hidden = IS_ENABLED(CONFIG_GARAGE_HIDDEN), .init = garage_init);

REINS_PAGE_DEFINE(garage, door, &garage_title, struct reins_no_state, .open = garage_door_open);
