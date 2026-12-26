/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Start reading here: this file starts Reins. The apps and pages of the image
 * are in reins_registry.c.
 */

#include <zephyr/init.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/iterable_sections.h>

#include <bridle/reins/reins.h>

#include "reins_internal.h"

LOG_MODULE_REGISTER(reins, CONFIG_REINS_LOG_LEVEL);

static bool running;

bool reins_is_running(void)
{
	return running;
}

static int reins_start(void)
{
	int ret = reins_registry_check();

	if (ret != 0) {
		LOG_ERR("Reins stays off, because its configuration has errors");
		return ret;
	}

	STRUCT_SECTION_FOREACH(reins_startup, startup) {
		ret = startup->handler();
		if (ret != 0) {
			LOG_ERR("Startup handler %s failed (%d), Reins continues", startup->name,
				ret);
		}
	}

	running = true;
	LOG_INF("Started");

	return 0;
}

SYS_INIT(reins_start, APPLICATION, CONFIG_REINS_INIT_PRIORITY);
