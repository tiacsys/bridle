/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/ztest.h>

#include "common.h"

/**
 * @brief Commands while Reins is off
 *
 * The home page of this image does not exist, so Reins does not start. A test program
 * must get an answer that says so, instead of waiting for a page that never opens.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell_off, test_every_command_says_that_reins_is_off)
{
	static const char *const commands[] = {
		"reins screen",
		"reins open shop",
		"reins action next",
	};

	ARRAY_FOR_EACH(commands, i) {
		run(commands[i], -ENODEV);
		expect("\"ok\":false");
		expect("\"error\":\"Reins is off\"");
	}
}

ZTEST_SUITE(reins_shell_off, NULL, wait_for_shell, NULL, NULL, NULL);
