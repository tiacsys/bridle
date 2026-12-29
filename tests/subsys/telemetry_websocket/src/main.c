/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The device and its reader are in the same firmware. The loopback interface connects them. */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/http/client.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/websocket.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/ztest.h>

#include <bridle/telemetry/telemetry.h>

#define ALIVE_MS   CONFIG_TELEMETRY_WEBSOCKET_ALIVE_MS
#define TIMEOUT_MS 2000
#define CLOSE_BUSY 4000

/* The start of each message: an array, then the number of its kind */
#define HELLO 0
#define BLOCK 1
#define EVENT 2

struct reader {
	int tcp;
	int ws;
	uint8_t buffer[512];
	uint8_t message[CONFIG_TELEMETRY_MESSAGE_SIZE + 1];
	uint32_t type;
};

static struct reader first, second;

TELEMETRY_GROUP_DEFINE(numbers, "numbers", TELEMETRY_I16, 10000,
		       TELEMETRY_CHANNEL("one", "V", 1.0f, 0.0f));

static void report_event(const char *text)
{
	telemetry_event(telemetry_now(), "test", "print", telemetry_text(text));
}

static int open_tcp(void)
{
	struct net_sockaddr_in address = {
		.sin_family = NET_AF_INET,
		.sin_port = net_htons(CONFIG_TELEMETRY_WEBSOCKET_PORT),
	};
	int sock = zsock_socket(NET_AF_INET, NET_SOCK_STREAM, NET_IPPROTO_TCP);

	zassert_true(sock >= 0, "socket: %d", errno);
	/* Both ends use the same buffers. A reader that hangs must not take all of them. */
	zassert_ok(zsock_setsockopt(sock, ZSOCK_SOL_SOCKET, ZSOCK_SO_RCVBUF, &(int){512},
				    sizeof(int)));
	(void)zsock_inet_pton(NET_AF_INET, "127.0.0.1", &address.sin_addr);
	zassert_ok(zsock_connect(sock, (struct net_sockaddr *)&address, sizeof(address)),
		   "connect: %d", errno);
	return sock;
}

static void open_reader(struct reader *reader)
{
	struct websocket_request request = {
		.host = "127.0.0.1",
		.url = "/telemetry",
		.tmp_buf = reader->buffer,
		.tmp_buf_len = sizeof(reader->buffer),
	};

	reader->tcp = open_tcp();
	reader->ws = websocket_connect(reader->tcp, &request, TIMEOUT_MS, NULL);
	zassert_true(reader->ws >= 0, "websocket: %d", reader->ws);
}

static void close_reader(struct reader *reader)
{
	if (reader->ws >= 0) {
		(void)websocket_disconnect(reader->ws);
		reader->ws = -1;
	}
	if (reader->tcp >= 0) {
		(void)zsock_close(reader->tcp);
		reader->tcp = -1;
	}
}

/* The next frame of one of these types, or an error */
static int receive(struct reader *reader, uint32_t types)
{
	k_timepoint_t end = sys_timepoint_calc(K_MSEC(TIMEOUT_MS));
	size_t size = 0;
	uint64_t remaining;
	int ret;

	while (!sys_timepoint_expired(end)) {
		ret = websocket_recv_msg(reader->ws, &reader->message[size],
					 sizeof(reader->message) - size, &reader->type, &remaining,
					 TIMEOUT_MS);
		if (ret < 0) {
			return ret;
		}
		size += ret;
		if (remaining > 0) {
			continue;
		}
		if (reader->type & types) {
			return size;
		}
		size = 0;
	}
	return -ETIMEDOUT;
}

static int expect_message(struct reader *reader, uint8_t kind)
{
	int size = receive(reader, WEBSOCKET_FLAG_BINARY | WEBSOCKET_FLAG_CLOSE);

	zassert_true(size > 0, "%d", size);
	zassert_true(reader->type & WEBSOCKET_FLAG_BINARY);
	zassert_equal(reader->message[1], kind, "%u", reader->message[1]);
	return size;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);
	first.ws = first.tcp = second.ws = second.tcp = -1;
}

static void after(void *fixture)
{
	ARG_UNUSED(fixture);
	close_reader(&first);
	close_reader(&second);
	/* The device needs a moment to see it. */
	k_msleep(300);
}

static void *setup(void)
{
	/* The server starts in a thread of its own. */
	k_msleep(100);
	return NULL;
}

ZTEST_SUITE(telemetry_websocket, NULL, setup, before, after, NULL);

static bool contains(const uint8_t *data, size_t size, const char *text)
{
	for (size_t i = 0; i + strlen(text) <= size; i++) {
		if (memcmp(&data[i], text, strlen(text)) == 0) {
			return true;
		}
	}
	return false;
}

ZTEST(telemetry_websocket, test_messages)
{
	int size;

	open_reader(&first);
	size = expect_message(&first, HELLO);
	zassert_true(contains(first.message, size, "numbers"));

	/* Two messages do not become one. */
	report_event("message A");
	report_event("message B");
	size = expect_message(&first, EVENT);
	zassert_true(contains(first.message, size, "message A"));
	zassert_false(contains(first.message, size, "message B"));
	size = expect_message(&first, EVENT);
	zassert_true(contains(first.message, size, "message B"));
}

ZTEST(telemetry_websocket, test_second_reader_is_refused)
{
	int size;

	open_reader(&first);
	expect_message(&first, HELLO);

	open_reader(&second);
	size = receive(&second, WEBSOCKET_FLAG_BINARY | WEBSOCKET_FLAG_CLOSE);
	zassert_true(size > 2, "%d", size);
	zassert_true(second.type & WEBSOCKET_FLAG_CLOSE);
	zassert_equal(sys_get_be16(second.message), CLOSE_BUSY);

	/* The first reader does not notice it. */
	report_event("still here");
	expect_message(&first, EVENT);
}

ZTEST(telemetry_websocket, test_next_reader)
{
	for (int i = 0; i < 5; i++) {
		open_reader(&first);
		expect_message(&first, HELLO);
		/* A browser that loads the page again does not wait. */
		close_reader(&first);
	}
}

/* Report samples for some time. No call must wait, whatever the reader does. */
static void report_samples(int duration_ms)
{
	int64_t end = k_uptime_get() + duration_ms;
	int16_t value = 0;

	while (k_uptime_get() < end) {
		int64_t start = k_uptime_get();

		for (int i = 0; i < 20; i++) {
			telemetry_samples(&numbers, telemetry_now(), &value, 1);
			value++;
		}
		zassert_true(k_uptime_get() - start < 50, "a source waits for the reader");
		k_msleep(10);
	}
}

ZTEST(telemetry_websocket, test_reader_that_hangs)
{
	open_reader(&first);
	expect_message(&first, HELLO);

	/* It keeps the connection, but it reads nothing and answers no ping. */
	report_samples(4 * ALIVE_MS + CONFIG_TELEMETRY_WEBSOCKET_SEND_TIMEOUT_MS + 500);

	open_reader(&second);
	expect_message(&second, HELLO);
}

ZTEST(telemetry_websocket, test_reader_that_is_silent)
{
	open_reader(&first);
	expect_message(&first, HELLO);

	/* Without data, only the missing answers to the pings show it. */
	k_msleep(4 * ALIVE_MS);

	open_reader(&second);
	expect_message(&second, HELLO);
}

ZTEST(telemetry_websocket, test_reader_that_answers)
{
	int64_t end = k_uptime_get() + 6 * ALIVE_MS;
	int pings = 0;
	int ret;

	open_reader(&first);
	expect_message(&first, HELLO);

	/* Without any data, the connection stays as long as the reader answers. */
	while (k_uptime_get() < end) {
		zassert_true(receive(&first, WEBSOCKET_FLAG_PING | WEBSOCKET_FLAG_CLOSE) >= 0);
		zassert_true(first.type & WEBSOCKET_FLAG_PING, "closed after %d pings", pings);
		ret = websocket_send_msg(first.ws, NULL, 0, WEBSOCKET_OPCODE_PONG, true, true,
					 TIMEOUT_MS);
		zassert_true(ret >= 0, "%d", ret);
		pings++;
	}
	report_event("still here");
	expect_message(&first, EVENT);
}

static size_t page_size;
static bool page_is_gzip;

static int page_part(struct http_response *response, enum http_final_call final, void *user_data)
{
	ARG_UNUSED(final);
	ARG_UNUSED(user_data);

	if (page_size == 0 && response->body_frag_len >= 2) {
		page_is_gzip = response->body_frag_start[0] == 0x1f &&
			       response->body_frag_start[1] == 0x8b;
	}
	page_size += response->body_frag_len;
	return 0;
}

ZTEST(telemetry_websocket, test_page)
{
	struct http_request request = {
		.method = HTTP_GET,
		.url = "/",
		.host = "127.0.0.1",
		.protocol = "HTTP/1.1",
		.response = page_part,
		.recv_buf = first.buffer,
		.recv_buf_len = sizeof(first.buffer),
	};

	Z_TEST_SKIP_IFNDEF(CONFIG_TELEMETRY_WEBSOCKET_PAGE);

	first.tcp = open_tcp();
	zassert_true(http_client_req(first.tcp, &request, TIMEOUT_MS, NULL) > 0);
	zassert_equal(request.internal.response.http_status_code, 200);
	zassert_true(page_is_gzip);
	zassert_equal(page_size, request.internal.response.content_length);
	zassert_true(page_size > 10000, "%zu", page_size);
}
