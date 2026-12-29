/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/http/server.h>
#include <zephyr/net/http/service.h>
#include <zephyr/net/websocket.h>

LOG_MODULE_REGISTER(telemetry_websocket, CONFIG_TELEMETRY_LOG_LEVEL);

static int accept_reader(int sock, struct http_request_ctx *request, void *user_data)
{
	ARG_UNUSED(sock);
	ARG_UNUSED(request);
	ARG_UNUSED(user_data);

	return -ENOTSUP;
}

static uint16_t port = CONFIG_TELEMETRY_WEBSOCKET_PORT;

/* An empty address means all addresses. */
#define HOST (sizeof(CONFIG_TELEMETRY_WEBSOCKET_HOST) > 1 ? CONFIG_TELEMETRY_WEBSOCKET_HOST : NULL)

HTTP_SERVICE_DEFINE(telemetry_service, HOST, &port, CONFIG_HTTP_SERVER_MAX_CLIENTS, 4, NULL, NULL,
		    NULL);

static uint8_t receive_buffer[128];

static struct http_resource_detail_websocket socket_detail = {
	.common.type = HTTP_RESOURCE_TYPE_WEBSOCKET,
	.common.bitmask_of_supported_http_methods = BIT(HTTP_GET),
	.cb = accept_reader,
	.data_buffer = receive_buffer,
	.data_buffer_len = sizeof(receive_buffer),
};

HTTP_RESOURCE_DEFINE(telemetry_socket, telemetry_service, "/telemetry", &socket_detail);
