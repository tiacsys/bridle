/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* CONFIG_TELEMETRY_WEBSOCKET_HOST is a name here. The server of Zephyr only knows IP addresses. */

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/ztest.h>

ZTEST_SUITE(telemetry_websocket_host, NULL, NULL, NULL, NULL, NULL);

ZTEST(telemetry_websocket_host, test_name_opens_no_port)
{
	struct net_sockaddr_in address = {
		.sin_family = NET_AF_INET,
		.sin_port = net_htons(CONFIG_TELEMETRY_WEBSOCKET_PORT),
	};
	int sock = zsock_socket(NET_AF_INET, NET_SOCK_STREAM, NET_IPPROTO_TCP);

	zassert_true(sock >= 0, "socket: %d", errno);
	/* The server would start in a thread of its own. */
	k_msleep(100);
	(void)zsock_inet_pton(NET_AF_INET, "127.0.0.1", &address.sin_addr);
	zassert_not_ok(zsock_connect(sock, (struct net_sockaddr *)&address, sizeof(address)));
	(void)zsock_close(sock);
}
