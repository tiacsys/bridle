/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay in boards/ says which pin the LED has to end up on.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>

#define LED DT_NODELABEL(grove_led_gl_led)

#define EXPECTED DT_PATH(zephyr_user)

#define ACTIVE_LEVEL (IS_ENABLED(CONFIG_TEST_LED_INVERTED) ? GPIO_ACTIVE_LOW : GPIO_ACTIVE_HIGH)

BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_PARENT(LED), gpio_leds), "not a gpio-leds LED");
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PARENT(LED)), "the LED is disabled");

BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR(LED, gpios), DT_GPIO_CTLR(EXPECTED, expected_gpios)),
	     "wrong GPIO controller");
BUILD_ASSERT(DT_GPIO_PIN(LED, gpios) == DT_GPIO_PIN(EXPECTED, expected_gpios), "wrong pin");
BUILD_ASSERT(DT_GPIO_FLAGS(LED, gpios) == ACTIVE_LEVEL, "wrong flags");

#if DT_NODE_EXISTS(DT_ALIAS(led0))
/* One driver instance serves the LEDs of the board and of the rig. */
BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(LED), DT_PARENT(DT_ALIAS(led0))),
	     "the LED is not in the group of the board");
#endif

BUILD_ASSERT(IS_ENABLED(CONFIG_LED_GPIO), "the driver is not enabled");

int main(void)
{
	/* Does not link if the driver has no instance for the LED. */
	return device_is_ready(DEVICE_DT_GET(DT_PARENT(LED))) ? 0 : 1;
}
