/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay in boards/ says which PWM channels the LEDs have to end up on.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>

#define EXPECTED DT_PATH(zephyr_user)

/*
 * The pin setting that rigc adds to the pin control state of the controller. Only
 * the first node of pinctrl-0 counts, some SoCs do not read the others.
 */
#define PIN_STATE(node)       DT_PINCTRL_0(DT_PWMS_CTLR(node), 0)
#define PIN_SETTING(node, nm) DT_CHILD(PIN_STATE(node), nm)

#define CHECK_LED(node, idx, pins)                                                                 \
	BUILD_ASSERT(DT_NODE_HAS_COMPAT(DT_PARENT(node), pwm_leds), "not a pwm-leds LED");         \
	BUILD_ASSERT(DT_SAME_NODE(DT_PWMS_CTLR(node), DT_PWMS_CTLR_BY_IDX(EXPECTED, idx)),         \
		     "wrong PWM controller");                                                      \
	BUILD_ASSERT(DT_PWMS_CHANNEL(node) == DT_PWMS_CHANNEL_BY_IDX(EXPECTED, idx),               \
		     "wrong channel");                                                             \
	BUILD_ASSERT(DT_PROP_BY_IDX(PIN_SETTING(node, pins), pinmux, 0) ==                         \
			     DT_PROP_BY_IDX(EXPECTED, expected_pinmux, idx),                       \
		     "the pin is not switched to PWM");                                            \
	BUILD_ASSERT(DT_PWMS_PERIOD(node) == DT_PWMS_PERIOD_BY_IDX(EXPECTED, idx), "wrong period")

#if defined(CONFIG_BOARD_SEEEDUINO_LOTUS)
/* The rig lotus_pwm_led */
#define LED_1 DT_NODELABEL(led_1_gpwm_led)
#define LED_2 DT_NODELABEL(led_2_gpwm_led)

CHECK_LED(LED_1, 0, rig_grove_d2_sig0);
CHECK_LED(LED_2, 1, rig_grove_d3_sig0);

BUILD_ASSERT(DT_SAME_NODE(DT_PARENT(LED_1), DT_PARENT(LED_2)), "the LEDs are not in one group");
#else
/* The shield as a rig of its own */
#define LED_1 DT_NODELABEL(grove_pwm_led_gpwm_led)

CHECK_LED(LED_1, 0, rig_grove_d17_sig0);
#endif

/* The setting of a pin that the rig does not use for PWM must not be there. */
BUILD_ASSERT(!DT_NODE_EXISTS(PIN_SETTING(LED_1, rig_grove_d17_sig1)), "SIG1 is switched to PWM");
BUILD_ASSERT(!DT_NODE_EXISTS(PIN_SETTING(LED_1, rig_grove_d2_sig1)), "SIG1 is switched to PWM");

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PARENT(LED_1)), "the LEDs are disabled");
BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PWMS_CTLR(LED_1)), "the PWM controller is disabled");

BUILD_ASSERT(IS_ENABLED(CONFIG_LED_PWM), "the driver is not enabled");

int main(void)
{
	/* Does not link if the driver has no instance for the LEDs. */
	return device_is_ready(DEVICE_DT_GET(DT_PARENT(LED_1))) ? 0 : 1;
}
