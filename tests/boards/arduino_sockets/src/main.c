/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay app.overlay lists all positions of the socket, and in the same
 * order those of the "arduino-header-r3" node.
 */

#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>

#define USER DT_PATH(zephyr_user)

#define NUM_POSITIONS 22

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

/* The labels that the older shields use must name the same controllers. */
#define SOCKET DT_NODELABEL(arduino_r3)

BUILD_ASSERT(DT_SAME_NODE(DT_PROP(SOCKET, socket_i2c), DT_NODELABEL(arduino_i2c)));
BUILD_ASSERT(DT_SAME_NODE(DT_PROP(SOCKET, socket_spi), DT_NODELABEL(arduino_spi)));
BUILD_ASSERT(DT_SAME_NODE(DT_PROP(SOCKET, socket_uart), DT_NODELABEL(arduino_serial)));

int main(void)
{
	return 0;
}
