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

#if defined(CONFIG_TEST_MODULE_IN_RIG_FILE)
#define LED    DT_NODELABEL(button_glb_led)
#define BUTTON DT_NODELABEL(button_glb_key)

BUILD_ASSERT(DT_SAME_NODE(LED, DT_ALIAS(led0)), "led0 is not the LED of the module");
BUILD_ASSERT(DT_SAME_NODE(BUTTON, DT_ALIAS(sw0)), "sw0 is not the button of the module");
#else
#define LED    DT_NODELABEL(grove_led_button_glb_led)
#define BUTTON DT_NODELABEL(grove_led_button_glb_key)
#endif

#define EXPECTED DT_PATH(zephyr_user)

#define CHECK_SIGNAL(node, idx, flags)                                                             \
	BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PARENT(node)), "disabled");                        \
	BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR(node, gpios),                                       \
				  DT_GPIO_CTLR_BY_IDX(EXPECTED, expected_gpios, idx)),             \
		     "wrong GPIO controller");                                                     \
	BUILD_ASSERT(DT_GPIO_PIN(node, gpios) ==                                                   \
			     DT_GPIO_PIN_BY_IDX(EXPECTED, expected_gpios, idx),                    \
		     "wrong pin");                                                                 \
	BUILD_ASSERT(DT_GPIO_FLAGS(node, gpios) == (flags), "wrong flags")

CHECK_SIGNAL(LED, 0, GPIO_ACTIVE_HIGH);
CHECK_SIGNAL(BUTTON, 1, GPIO_PULL_UP | GPIO_ACTIVE_LOW);

BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_PARENT(LED), gpio_leds), "not a gpio-leds LED");
BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_PARENT(BUTTON), gpio_keys), "not a gpio-keys button");
BUILD_ASSERT(DT_PROP(BUTTON, zephyr_code) == INPUT_KEY_0, "wrong key code");

/* One driver instance serves the LEDs or buttons of the board and of the rig. */
#if DT_NODE_EXISTS(DT_ALIAS(sw0))
BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(BUTTON), DT_PARENT(DT_ALIAS(sw0))),
	     "the button is not in the group of the board");
#endif
#if DT_NODE_EXISTS(DT_ALIAS(led0))
BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(LED), DT_PARENT(DT_ALIAS(led0))),
	     "the LED is not in the group of the board");
#endif

BUILD_ASSERT(IS_ENABLED(CONFIG_INPUT_GPIO_KEYS), "the driver of the button is not enabled");
BUILD_ASSERT(IS_ENABLED(CONFIG_LED_GPIO), "the driver of the LED is not enabled");

int main(void)
{
	/* Does not link if a driver has no instance for the module. */
	return device_is_ready(DEVICE_DT_GET(DT_PARENT(BUTTON))) &&
			       device_is_ready(DEVICE_DT_GET(DT_PARENT(LED)))
		       ? 0
		       : 1;
}
