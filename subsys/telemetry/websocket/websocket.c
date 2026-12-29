/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One thread sends the messages of the telemetry to one reader: one WebSocket message for each
 * message of the telemetry. The HTTP server accepts the connection and gives it to this thread.
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/http/server.h>
#include <zephyr/net/http/service.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/websocket.h>
#include <zephyr/sys/byteorder.h>

#include <bridle/telemetry/telemetry.h>

LOG_MODULE_REGISTER(telemetry_websocket, CONFIG_TELEMETRY_LOG_LEVEL);

/* How long to wait for a message before the thread looks at the connection again */
#define READ_TIMEOUT_MS 100
/*
 * How long a new reader waits for the end of the one before. A browser that loads the page
 * again connects before the thread knows that the old connection is closed.
 */
#define HANDOVER_MS     (5 * READ_TIMEOUT_MS)
#define CLOSE_MS        100
/* A reader that sends all the time must not stop the messages, or a script. */
#define FRAMES_PER_PASS 8

#define CLOSE_GOING_AWAY 1001
/*
 * The codes from 4000 on are free for applications. With one of them, the page of the telemetry
 * shows the reason and does not try again.
 */
#define CLOSE_BUSY       4000
#define CLOSE_TOO_LARGE  4001

BUILD_ASSERT(CONFIG_WEBSOCKET_MAX_CONTEXTS >= 2,
	     "A second reader needs a WebSocket until it knows that the device is busy");

BUILD_ASSERT(CONFIG_TELEMETRY_WEBSOCKET_THREAD_PRIORITY < CONFIG_NUM_PREEMPT_PRIORITIES,
	     "This is the priority of the idle thread");

/* An empty address means all addresses. */
#define HOST (sizeof(CONFIG_TELEMETRY_WEBSOCKET_HOST) > 1 ? CONFIG_TELEMETRY_WEBSOCKET_HOST : NULL)

/* Taken as long as there is a reader */
static K_SEM_DEFINE(slot, 1, 1);
K_MSGQ_DEFINE(accepted, sizeof(int), 1, sizeof(int));

static int send_close(int sock, uint16_t code, const char *reason)
{
	uint8_t frame[2 + 64];
	size_t len = MIN(strlen(reason), sizeof(frame) - 2);

	sys_put_be16(code, frame);
	memcpy(&frame[2], reason, len);

	/*
	 * After a failure here, the end of the WebSocket does not send another frame. Without
	 * this, it can wait forever for a reader that hangs.
	 */
	return websocket_send_msg(sock, frame, 2 + len, WEBSOCKET_OPCODE_CLOSE, false, true,
				  CLOSE_MS);
}

/* The HTTP server uses all addresses if it cannot read the one it gets. */
static bool host_is_valid(void)
{
	struct net_in6_addr address;

	return HOST == NULL ||
	       (IS_ENABLED(CONFIG_NET_IPV6) &&
		zsock_inet_pton(NET_AF_INET6, HOST, &address) == 1) ||
	       (IS_ENABLED(CONFIG_NET_IPV4) && zsock_inet_pton(NET_AF_INET, HOST, &address) == 1);
}

/* Runs in the thread of the HTTP server. After an error, the server closes the connection. */
static int accept_reader(int sock, struct http_request_ctx *request, void *user_data)
{
	ARG_UNUSED(request);
	ARG_UNUSED(user_data);

	/* The application can start the server although this service does not. */
	if (!host_is_valid()) {
		return -EACCES;
	}

	if (k_sem_take(&slot, K_MSEC(HANDOVER_MS)) != 0) {
		LOG_WRN("Refused a second reader");
		(void)send_close(sock, CLOSE_BUSY, "The device already has another reader.");
		return -EBUSY;
	}

	return k_msgq_put(&accepted, &sock, K_NO_WAIT);
}

/* Read what the reader sent. Return 0 as long as the connection is good. */
static int check_reader(int sock, int64_t *heard)
{
	uint8_t data[125]; /* the most that a ping can contain */
	uint64_t remaining;
	uint32_t type = 0;
	int ret;

	for (int i = 0; i < FRAMES_PER_PASS; i++) {
		ret = websocket_recv_msg(sock, data, sizeof(data), &type, &remaining, 0);
		if (ret == -EAGAIN) {
			return 0;
		}
		if (ret < 0) {
			return ret;
		}
		*heard = k_uptime_get();
		if (type & WEBSOCKET_FLAG_CLOSE) {
			return -ENOTCONN;
		}
		if (type & WEBSOCKET_FLAG_PING) {
			ret = websocket_send_msg(sock, data, ret, WEBSOCKET_OPCODE_PONG, false,
						 true, CONFIG_TELEMETRY_WEBSOCKET_SEND_TIMEOUT_MS);
			if (ret < 0) {
				return ret;
			}
		}
	}
	return 0;
}

static int serve(int sock, struct telemetry_reader *reader)
{
	static uint8_t message[CONFIG_TELEMETRY_MESSAGE_SIZE];
	int64_t heard = k_uptime_get();
	int64_t asked = heard;
	int64_t now;
	int ret;

	while (true) {
		ret = telemetry_read(reader, message, sizeof(message), K_MSEC(READ_TIMEOUT_MS));
		if (ret > 0) {
			ret = websocket_send_msg(sock, message, ret, WEBSOCKET_OPCODE_DATA_BINARY,
						 false, true,
						 CONFIG_TELEMETRY_WEBSOCKET_SEND_TIMEOUT_MS);
		}
		if (ret < 0 && ret != -EAGAIN) {
			return ret;
		}

		ret = check_reader(sock, &heard);
		if (ret < 0) {
			return ret;
		}

		now = k_uptime_get();
		if (now - heard > 3 * CONFIG_TELEMETRY_WEBSOCKET_ALIVE_MS) {
			return -ETIMEDOUT;
		}
		if (now - asked >= CONFIG_TELEMETRY_WEBSOCKET_ALIVE_MS) {
			asked = now;
			ret = websocket_send_msg(sock, NULL, 0, WEBSOCKET_OPCODE_PING, false, true,
						 CONFIG_TELEMETRY_WEBSOCKET_SEND_TIMEOUT_MS);
			if (ret < 0) {
				return ret;
			}
		}
	}
}

static void telemetry_websocket_thread(void *p1, void *p2, void *p3)
{
	struct telemetry_reader reader;
	int sock;
	int ret;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	if (!host_is_valid()) {
		LOG_ERR("\"%s\" is not an IP address of this device", HOST);
		return;
	}

	/* The application can have services of its own, and start the server itself. */
	ret = http_server_start();
	if (ret < 0 && ret != -EALREADY) {
		LOG_ERR("The HTTP server does not start (%d)", ret);
		return;
	}
	LOG_INF("Port %d", CONFIG_TELEMETRY_WEBSOCKET_PORT);

	while (true) {
		(void)k_msgq_get(&accepted, &sock, K_FOREVER);

		ret = telemetry_open(&reader);
		if (ret < 0) {
			LOG_WRN("The telemetry has another reader");
			(void)send_close(sock, CLOSE_BUSY, "The telemetry has another reader.");
		} else {
			LOG_INF("Reader connected");
			ret = serve(sock, &reader);
			telemetry_close(&reader);
			LOG_INF("Reader gone (%d)", ret);
			if (ret == -EMSGSIZE) {
				LOG_ERR("CONFIG_TELEMETRY_MESSAGE_SIZE is too small");
				(void)send_close(sock, CLOSE_TOO_LARGE,
						 "CONFIG_TELEMETRY_MESSAGE_SIZE is too small.");
			} else {
				(void)send_close(sock, CLOSE_GOING_AWAY, "");
			}
		}
		(void)websocket_unregister(sock);
		k_sem_give(&slot);
	}
}

K_THREAD_DEFINE(telemetry_websocket, CONFIG_TELEMETRY_WEBSOCKET_STACK_SIZE,
		telemetry_websocket_thread, NULL, NULL, NULL,
		K_PRIO_PREEMPT(CONFIG_TELEMETRY_WEBSOCKET_THREAD_PRIORITY), 0, 0);

static uint16_t port = CONFIG_TELEMETRY_WEBSOCKET_PORT;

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

#if defined(CONFIG_TELEMETRY_WEBSOCKET_PAGE)
static const uint8_t page[] = {
#include "telemetry_page.inc"
};

static struct http_resource_detail_static page_detail = {
	.common.type = HTTP_RESOURCE_TYPE_STATIC,
	.common.bitmask_of_supported_http_methods = BIT(HTTP_GET),
	.common.content_encoding = "gzip",
	.common.content_type = "text/html",
	.static_data = page,
	.static_data_len = sizeof(page),
};

HTTP_RESOURCE_DEFINE(telemetry_page, telemetry_service, "/", &page_detail);
#endif /* CONFIG_TELEMETRY_WEBSOCKET_PAGE */
