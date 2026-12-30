/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay app.overlay lists all positions of the socket, and in the same
 * order those of the "seeed,xiao-gpio" node.
 */

#include <dt-bindings/pinctrl/samd21-da1gXabcd-pinctrl.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>

#define USER   DT_PATH(zephyr_user)
#define SOCKET DT_NODELABEL(xiao)

#define NUM_POSITIONS 11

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

/* The pin settings of a controller, in the order of the board. */
#define PINMUX(ctlr, idx) DT_PROP_BY_IDX(DT_CHILD(DT_PINCTRL_0(ctlr, 0), group1), pinmux, idx)

/* D1 is PA4 with channel 4, and D2 is PA10 with channel 18. */
#define CHECK_ADC(idx, channel, setting)                                                           \
	BUILD_ASSERT(DT_SAME_NODE(DT_IO_CHANNELS_CTLR_BY_IDX(USER, idx), DT_NODELABEL(adc)));      \
	BUILD_ASSERT(DT_IO_CHANNELS_INPUT_BY_IDX(USER, idx) == channel, "wrong ADC channel");      \
	BUILD_ASSERT(PINMUX(DT_NODELABEL(adc), idx) == setting, "no ADC pin setting")

CHECK_ADC(0, 4, PA4B_ADC_AIN4);
CHECK_ADC(1, 18, PA10B_ADC_AIN18);

/* SDA on D4 and SCL on D5 */
#define I2C DT_PROP(SOCKET, socket_i2c)
BUILD_ASSERT(DT_NODE_HAS_COMPAT(I2C, atmel_sam0_i2c) && DT_NODE_HAS_STATUS_OKAY(I2C));
BUILD_ASSERT(PINMUX(I2C, 0) == PA8D_SERCOM2_PAD0 && PINMUX(I2C, 1) == PA9D_SERCOM2_PAD1);

/* MISO on D9, MOSI on D10 and SCK on D8 */
#define SPI DT_PROP(SOCKET, socket_spi)
BUILD_ASSERT(DT_NODE_HAS_COMPAT(SPI, atmel_sam0_spi) && DT_NODE_HAS_STATUS_OKAY(SPI));
BUILD_ASSERT(PINMUX(SPI, 0) == PA5D_SERCOM0_PAD1 && PINMUX(SPI, 1) == PA6D_SERCOM0_PAD2 &&
	     PINMUX(SPI, 2) == PA7D_SERCOM0_PAD3);

/* RX on D7 and TX on D6 */
#define UART DT_PROP(SOCKET, socket_uart)
BUILD_ASSERT(DT_NODE_HAS_COMPAT(UART, atmel_sam0_uart) && DT_NODE_HAS_STATUS_OKAY(UART));
BUILD_ASSERT(PINMUX(UART, 0) == PB9D_SERCOM4_PAD1 && PINMUX(UART, 1) == PB8D_SERCOM4_PAD0);

int main(void)
{
	return 0;
}
