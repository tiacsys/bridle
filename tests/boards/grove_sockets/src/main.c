/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay in boards/ lists both signals of each socket, and in the same
 * order those of the "seeed,grove-connector" node for the same connector.
 */

#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/util.h>

#define USER DT_PATH(zephyr_user)

#if !DT_NODE_HAS_PROP(USER, socket_gpios)
#error "no overlay for this board in boards/"
#endif

#define SIGNALS_PER_SOCKET 2

#define CHECK_SIGNAL(node, prop, idx)                                                              \
	BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR_BY_IDX(node, prop, idx),                            \
				  DT_GPIO_CTLR_BY_IDX(node, connector_gpios, idx)),                \
		     "socket and connector are on different GPIO controllers");                    \
	BUILD_ASSERT(DT_GPIO_PIN_BY_IDX(node, prop, idx) ==                                        \
			     DT_GPIO_PIN_BY_IDX(node, connector_gpios, idx),                       \
		     "socket and connector are on different pins");

DT_FOREACH_PROP_ELEM(USER, socket_gpios, CHECK_SIGNAL)

BUILD_ASSERT(DT_PROP_LEN(USER, socket_gpios) == DT_PROP_LEN(USER, connector_gpios),
	     "the overlay does not list a connector signal for each socket signal");
BUILD_ASSERT(DT_PROP_LEN(USER, socket_gpios) ==
		     SIGNALS_PER_SOCKET * DT_NUM_INST_STATUS_OKAY(socket_grove),
	     "the overlay does not list all sockets of the board");

int main(void)
{
	return 0;
}
