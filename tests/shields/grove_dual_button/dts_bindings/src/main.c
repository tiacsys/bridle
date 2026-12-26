/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay in boards/ says which pins the two signals have to end up on.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zephyr/sys/util.h>

#define BUTTON_1 DT_NODELABEL(grove_dual_button_gdb_key1)
#define BUTTON_2 DT_NODELABEL(grove_dual_button_gdb_key2)

#define EXPECTED DT_PATH(zephyr_user)

#define CHECK_BUTTON(node, idx, code)                                                              \
	BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_PARENT(node), gpio_keys), "not a gpio-keys button");    \
	BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR(node, gpios),                                       \
				  DT_GPIO_CTLR_BY_IDX(EXPECTED, expected_gpios, idx)),             \
		     "wrong GPIO controller");                                                     \
	BUILD_ASSERT(DT_GPIO_PIN(node, gpios) ==                                                   \
			     DT_GPIO_PIN_BY_IDX(EXPECTED, expected_gpios, idx),                    \
		     "wrong pin");                                                                 \
	BUILD_ASSERT(DT_GPIO_FLAGS(node, gpios) == (GPIO_PULL_UP | GPIO_ACTIVE_LOW),               \
		     "wrong flags");                                                               \
	BUILD_ASSERT(DT_PROP(node, zephyr_code) == (code), "wrong key code")

CHECK_BUTTON(BUTTON_1, 0, INPUT_KEY_0);
CHECK_BUTTON(BUTTON_2, 1, INPUT_KEY_1);

BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(BUTTON_1), DT_PARENT(BUTTON_2)),
	     "the buttons are not in one group");
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PARENT(BUTTON_1)), "the buttons are disabled");

#if DT_NODE_EXISTS(DT_ALIAS(sw0))
/* One driver instance serves the buttons of the board and of the rig. */
BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(BUTTON_1), DT_PARENT(DT_ALIAS(sw0))),
	     "the buttons are not in the group of the board");
#endif

BUILD_ASSERT(IS_ENABLED(CONFIG_INPUT_GPIO_KEYS), "the driver is not enabled");

int main(void)
{
	/* Does not link if the driver has no instance for the buttons. */
	return device_is_ready(DEVICE_DT_GET(DT_PARENT(BUTTON_1))) ? 0 : 1;
}
