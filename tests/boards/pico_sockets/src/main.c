/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay app.overlay lists all positions of the socket, and in the same
 * order those of the "raspberrypi,pico-header-r3" node.
 */

#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/dt-bindings/pinctrl/rpi-pico-rp2040-pinctrl.h>
#include <zephyr/sys/util.h>

#define USER   DT_PATH(zephyr_user)
#define SOCKET DT_NODELABEL(rpipico_r3)

#define NUM_POSITIONS 26

#define CHECK_POSITION(node, prop, idx)                                                            \
	BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR_BY_IDX(node, prop, idx),                            \
				  DT_GPIO_CTLR_BY_IDX(node, header_gpios, idx)),                   \
		     "socket and header are on different GPIO controllers");                       \
	BUILD_ASSERT(DT_GPIO_PIN_BY_IDX(node, prop, idx) ==                                        \
			     DT_GPIO_PIN_BY_IDX(node, header_gpios, idx),                          \
		     "socket and header are on different pins");

DT_FOREACH_PROP_ELEM(USER, socket_gpios, CHECK_POSITION)

BUILD_ASSERT(DT_PROP_LEN(USER, socket_gpios) == NUM_POSITIONS);
BUILD_ASSERT(DT_PROP_LEN(USER, header_gpios) == NUM_POSITIONS);

/* The RP2040 has PWM channel N modulo 16 on GPIO N. */
#define PIN(idx) DT_GPIO_PIN_BY_IDX(USER, socket_gpios, idx)

#define CHECK_PINMUX(group, pin)                                                                   \
	BUILD_ASSERT(DT_PROP_BY_IDX(group, pinmux, 0) ==                                           \
			     RP2XXX_PINMUX(pin, RP2_PINCTRL_GPIO_FUNC_PWM),                        \
		     "the pin setting is not PWM on the pin of this position");

#define CHECK_PWM(node, prop, idx)                                                                 \
	BUILD_ASSERT(DT_SAME_NODE(DT_PWMS_CTLR_BY_IDX(node, idx), DT_NODELABEL(pwm)));             \
	BUILD_ASSERT(DT_PWMS_CHANNEL_BY_IDX(node, idx) == PIN(idx) % 16, "wrong PWM channel");     \
	DT_FOREACH_CHILD_VARGS(DT_PHANDLE_BY_IDX(node, pwm_settings, idx), CHECK_PINMUX, PIN(idx))

DT_FOREACH_PROP_ELEM(USER, pwms, CHECK_PWM)

BUILD_ASSERT(DT_PROP_LEN(USER, pwms) == NUM_POSITIONS);

/* The socket must name the same settings as the overlay. */
#define CHECK_SETTING(name, idx)                                                                   \
	BUILD_ASSERT(DT_SAME_NODE(DT_PROP(SOCKET, socket_pwm_pinctrl_##name),                      \
				  DT_PHANDLE_BY_IDX(USER, pwm_settings, idx)),                     \
		     "wrong pin setting for " #name);

CHECK_SETTING(d0, 0)
CHECK_SETTING(d1, 1)
CHECK_SETTING(d2, 2)
CHECK_SETTING(d3, 3)
CHECK_SETTING(d4, 4)
CHECK_SETTING(d5, 5)
CHECK_SETTING(d6, 6)
CHECK_SETTING(d7, 7)
CHECK_SETTING(d8, 8)
CHECK_SETTING(d9, 9)
CHECK_SETTING(d10, 10)
CHECK_SETTING(d11, 11)
CHECK_SETTING(d12, 12)
CHECK_SETTING(d13, 13)
CHECK_SETTING(d14, 14)
CHECK_SETTING(d15, 15)
CHECK_SETTING(d16, 16)
CHECK_SETTING(d17, 17)
CHECK_SETTING(d18, 18)
CHECK_SETTING(d19, 19)
CHECK_SETTING(d20, 20)
CHECK_SETTING(d21, 21)
CHECK_SETTING(d22, 22)
CHECK_SETTING(a0, 23)
CHECK_SETTING(a1, 24)
CHECK_SETTING(a2, 25)

#define CHECK_ADC(node, prop, idx)                                                                 \
	BUILD_ASSERT(DT_SAME_NODE(DT_IO_CHANNELS_CTLR_BY_IDX(node, idx), DT_NODELABEL(adc)));      \
	BUILD_ASSERT(DT_IO_CHANNELS_INPUT_BY_IDX(node, idx) + 26 ==                                \
			     DT_GPIO_PIN_BY_IDX(node, adc_gpios, idx),                             \
		     "wrong ADC channel");

DT_FOREACH_PROP_ELEM(USER, io_channels, CHECK_ADC)

/* The pins of a bus, in the settings that its controller uses. */
#define BUS_PINS(prop, group) DT_CHILD(DT_PINCTRL_0(DT_PROP(SOCKET, prop), 0), group)

BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_i2c_d6, group1), pinmux, 0) == I2C1_SDA_P6);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_i2c_d6, group1), pinmux, 1) == I2C1_SCL_P7);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_i2c_d4, group1), pinmux, 0) == I2C0_SDA_P4);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_i2c_d4, group1), pinmux, 1) == I2C0_SCL_P5);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_uart_d4, group1), pinmux, 0) == UART1_TX_P4);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_uart_d4, group2), pinmux, 0) == UART1_RX_P5);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_uart_d0, group1), pinmux, 0) == UART0_TX_P0);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_uart_d0, group2), pinmux, 0) == UART0_RX_P1);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_spi_d16, group1), pinmux, 0) == SPI0_CSN_P17);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_spi_d16, group1), pinmux, 1) == SPI0_SCK_P18);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_spi_d16, group1), pinmux, 2) == SPI0_TX_P19);
BUILD_ASSERT(DT_PROP_BY_IDX(BUS_PINS(socket_spi_d16, group2), pinmux, 0) == SPI0_RX_P16);

/* I2C0 is not on D8 and D9 by default, so the socket names the settings. */
#define I2C_D8_PINS DT_CHILD(DT_PROP(SOCKET, socket_pinctrl_i2c_d8), group1)

BUILD_ASSERT(DT_SAME_NODE(DT_PROP(SOCKET, socket_i2c_d8), DT_NODELABEL(i2c0)));
BUILD_ASSERT(DT_PROP_BY_IDX(I2C_D8_PINS, pinmux, 0) == I2C0_SDA_P8);
BUILD_ASSERT(DT_PROP_BY_IDX(I2C_D8_PINS, pinmux, 1) == I2C0_SCL_P9);

int main(void)
{
	return 0;
}
