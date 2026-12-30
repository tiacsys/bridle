/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay of each rig lists its buttons, and in the same order the pins of
 * the older header node that they have to be on.
 */

#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/sys/util.h>

#define USER DT_PATH(zephyr_user)

#define BUTTON(node, idx) DT_PHANDLE_BY_IDX(node, buttons, idx)

#define CHECK_BUTTON(node, prop, idx)                                                              \
	BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR(BUTTON(node, idx), gpios),                          \
				  DT_GPIO_CTLR_BY_IDX(node, expected_gpios, idx)),                 \
		     "a button is on the wrong GPIO controller");                                  \
	BUILD_ASSERT(DT_GPIO_PIN(BUTTON(node, idx), gpios) ==                                      \
			     DT_GPIO_PIN_BY_IDX(node, expected_gpios, idx),                        \
		     "a button is on the wrong pin");

DT_FOREACH_PROP_ELEM(USER, buttons, CHECK_BUTTON)

BUILD_ASSERT(DT_PROP_LEN(USER, buttons) == DT_PROP_LEN(USER, expected_gpios));

/* The controller of each sensor. It has to be on, and on the right pins. */
#define CHECK_SENSOR(node, idx)                                                                    \
	BUILD_ASSERT(DT_SAME_NODE(DT_BUS(node), DT_PHANDLE_BY_IDX(USER, expected_i2c, idx)),       \
		     "a sensor is on the wrong I2C controller");                                   \
	BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_BUS(node)), "the I2C controller is off");          \
	COND_CODE_1(DT_NODE_HAS_PROP(USER, expected_sda), (CHECK_SDA(node, idx)), ())

#define CHECK_SDA(node, idx)                                                                       \
	BUILD_ASSERT(DT_PROP_BY_IDX(DT_CHILD(DT_PINCTRL_0(DT_BUS(node), 0), group1), pinmux, 0) == \
			     DT_PROP_BY_IDX(USER, expected_sda, idx),                              \
		     "the I2C controller is on the wrong pins");

DT_FOREACH_STATUS_OKAY_VARGS(bosch_bme280, CHECK_SENSOR, 0)
DT_FOREACH_STATUS_OKAY_VARGS(infineon_dps310, CHECK_SENSOR, 1)

/* A PWM LED needs its channel, and the pin setting that rigc adds for it. */
#define LED(node, idx) DT_PHANDLE_BY_IDX(node, pwm_leds, idx)

#define CHECK_LED(node, prop, idx)                                                                 \
	BUILD_ASSERT(DT_SAME_NODE(DT_PWMS_CTLR(LED(node, idx)), DT_NODELABEL(pwm)));               \
	BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_NODELABEL(pwm)));                                  \
	BUILD_ASSERT(DT_PWMS_CHANNEL(LED(node, idx)) ==                                            \
			     DT_PROP_BY_IDX(node, expected_channels, idx),                         \
		     "a PWM LED is on the wrong channel");                                         \
	BUILD_ASSERT(DT_PROP_BY_IDX(DT_PHANDLE_BY_IDX(node, pwm_settings, idx), pinmux, 0) ==      \
			     DT_PROP_BY_IDX(node, expected_pwm_pinmux, idx),                       \
		     "a PWM LED has the wrong pin setting");

#if DT_NODE_HAS_PROP(USER, pwm_leds)
DT_FOREACH_PROP_ELEM(USER, pwm_leds, CHECK_LED)
#endif

int main(void)
{
	return 0;
}
