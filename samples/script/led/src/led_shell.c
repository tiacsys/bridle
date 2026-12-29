/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Shell commands of the LED */

#include <errno.h>
#include <stdint.h>

#include <zephyr/shell/shell.h>

#include "led.h"

static int report(const struct shell *sh, int ret)
{
	if (ret != 0) {
		shell_error(sh, "the LED does not work (error %d)", ret);
	}

	return ret;
}

static int cmd_on(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return report(sh, led_set(true));
}

static int cmd_off(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return report(sh, led_set(false));
}

static int cmd_blink(const struct shell *sh, size_t argc, char **argv)
{
	int err = 0;
	unsigned long count;
	unsigned long period_ms;
	int ret = -EINVAL;

	ARG_UNUSED(argc);

	count = shell_strtoul(argv[1], 10, &err);
	period_ms = shell_strtoul(argv[2], 10, &err);

	/* Check the size first: on a 64-bit target, the service would get only 32 bits. */
	if (err == 0 && count <= UINT32_MAX && period_ms <= UINT32_MAX) {
		ret = led_blink(count, period_ms);
	}
	if (ret == -EINVAL) {
		shell_error(sh, "the count must be 1 to %d, the period %d to %d ms", LED_BLINKS_MAX,
			    LED_PERIOD_MIN_MS, LED_PERIOD_MAX_MS);
		return ret;
	}

	return report(sh, ret);
}

static int cmd_status(const struct shell *sh, size_t argc, char **argv)
{
	struct led_state state;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	led_get_state(&state);
	if (state.error != 0) {
		return report(sh, state.error);
	}
	shell_print(sh, "%s%s", state.on ? "on" : "off", state.finished ? "" : ", blinking");

	return 0;
}

/* The shell checks the number of arguments: 1 and 3 include the name of the command. */
/* clang-format off */
SHELL_STATIC_SUBCMD_SET_CREATE(led_commands,
	SHELL_CMD_ARG(on, NULL, "Switch the LED on", cmd_on, 1, 0),
	SHELL_CMD_ARG(off, NULL, "Switch the LED off", cmd_off, 1, 0),
	SHELL_CMD_ARG(blink, NULL, "Blink: <count> <period in ms>", cmd_blink, 3, 0),
	SHELL_CMD_ARG(status, NULL, "Show the state of the LED", cmd_status, 1, 0),
	SHELL_SUBCMD_SET_END
);
/* clang-format on */

SHELL_CMD_REGISTER(led, &led_commands, "LED commands", NULL);
