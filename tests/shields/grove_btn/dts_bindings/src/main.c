/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay in boards/ says which pin the button has to end up on.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zephyr/sys/util.h>

#if defined(CONFIG_TEST_BUTTON_IN_RIG_FILE)
#define BUTTON DT_NODELABEL(button_gb_key)
#else
#define BUTTON DT_NODELABEL(grove_btn_gb_key)
#endif

#define EXPECTED DT_PATH(zephyr_user)

#define ACTIVE_LEVEL (IS_ENABLED(CONFIG_TEST_BUTTON_INVERTED) ? GPIO_ACTIVE_LOW : GPIO_ACTIVE_HIGH)

BUILD_ASSERT(DT_NODE_EXISTS(BUTTON), "the rig did not create the button");
BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_PARENT(BUTTON), gpio_keys), "not a gpio-keys button");
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PARENT(BUTTON)), "the button is disabled");

BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR(BUTTON, gpios), DT_GPIO_CTLR(EXPECTED, expected_gpios)),
	     "wrong GPIO controller");
BUILD_ASSERT(DT_GPIO_PIN(BUTTON, gpios) == DT_GPIO_PIN(EXPECTED, expected_gpios), "wrong pin");
BUILD_ASSERT(DT_GPIO_FLAGS(BUTTON, gpios) == (GPIO_PULL_DOWN | ACTIVE_LEVEL), "wrong flags");
BUILD_ASSERT(DT_PROP(BUTTON, zephyr_code) == INPUT_KEY_0, "wrong key code");

#if DT_NODE_EXISTS(DT_ALIAS(sw0))
/* One driver instance serves the buttons of the board and of the rig. */
BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(BUTTON), DT_PARENT(DT_ALIAS(sw0))),
	     "the button is not in the group of the board");
#endif

BUILD_ASSERT(IS_ENABLED(CONFIG_INPUT_GPIO_KEYS), "the driver is not enabled");

int main(void)
{
	/* Does not link if the driver has no instance for the button. */
	return device_is_ready(DEVICE_DT_GET(DT_PARENT(BUTTON))) ? 0 : 1;
}
