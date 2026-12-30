/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The device and its client are in the same firmware. The loopback interface connects them. */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/loopback.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/ztest.h>

#include <bridle/boot_number.h>
#include <bridle/rpc/rpc.h>

#define INTERVAL_MS CONFIG_RPC_ALIVE_INTERVAL_MS
#define LOST_MS     (INTERVAL_MS * CONFIG_RPC_ALIVE_MISSED)
#define TIMEOUT_MS  2000

/* The first two bytes of the answers: a list, then its kind */
#define HELLO  0x8201
#define RESULT 0x8303
#define ERROR  0x8504
#define ALIVE  0x8107
#define BYE    0x8108

#define ERROR_REFUSED 3

/* ---- The device ---- */

static int runs;
static int wait_ms;
static atomic_t lost_count;
static atomic_t bye_count;

struct large {
	struct rpc_bytes bytes;
};

RPC_GROUP_DEFINE(test, "For the tests");

static int count(struct rpc_call *call, const struct rpc_none *params, struct rpc_none *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);
	ARG_UNUSED(result);

	runs++;
	k_msleep(wait_ms);

	return 0;
}

static int large(struct rpc_call *call, const struct rpc_none *params, struct large *result)
{
	static uint8_t bytes[900];

	ARG_UNUSED(call);
	ARG_UNUSED(params);

	ARRAY_FOR_EACH(bytes, i) {
		bytes[i] = (uint8_t)i;
	}
	result->bytes.data = bytes;
	result->bytes.size = sizeof(bytes);

	return 0;
}

RPC_METHOD_DEFINE(test, count, RPC_CONTROLS, "Count the calls", count, RPC_NO_PARAMS,
		  RPC_NO_RESULT);
RPC_METHOD_DEFINE(test, large, RPC_READS, "Return many bytes", large, RPC_NO_PARAMS,
		  RPC_RESULT(struct large, RPC_FIELD(bytes, "", "Many bytes")));

static void session_ended(enum rpc_end end)
{
	atomic_inc(end == RPC_END_LOST ? &lost_count : &bye_count);
}

RPC_LISTENER_DEFINE(test_listener, session_ended);

/* ---- The client ---- */

struct message {
	size_t size;
	uint8_t data[64];
};

/* Messages with their length in front */
#define MESSAGE(...)                                                                               \
	{                                                                                          \
		.size = 4 + sizeof((uint8_t[]){__VA_ARGS__}),                                      \
		.data = {0, 0, 0, sizeof((uint8_t[]){__VA_ARGS__}), __VA_ARGS__}                   \
	}

static const struct message open_message =
	MESSAGE(0x82, 0x00, 0xa2, 0x67, 'v', 'e', 'r', 's', 'i', 'o', 'n', 0x01, 0x66, 'c', 'l',
		'i', 'e', 'n', 't', 0x61, 'x');
static const struct message alive_message = MESSAGE(0x81, 0x07);
static const struct message bye_message = MESSAGE(0x81, 0x08);

static int first = -1;
static int second = -1;
static uint8_t answer[CONFIG_RPC_MESSAGE_SIZE];
static size_t answer_size;

static struct message call_message(const char *name, uint8_t id)
{
	struct message message =
		MESSAGE(0x85, 0x02, 0x18, 0, 0x64, 't', 'e', 's', 't', 0x65, 0, 0, 0, 0, 0, 0xa0);

	message.data[4 + 3] = id;
	memcpy(&message.data[4 + 10], name, 5);

	return message;
}

/* The id of a result. A small number has a shorter form. */
static int answer_id(void)
{
	return answer[2] == 0x18 ? answer[3] : answer[2];
}

/* Return true if the last answer contains this text. */
static bool contains(const char *text)
{
	size_t size = strlen(text);

	for (size_t i = 0; i + size <= answer_size; i++) {
		if (memcmp(&answer[i], text, size) == 0) {
			return true;
		}
	}

	return false;
}

static uint32_t session_count(void)
{
	/* The number of the session follows directly after the number of the start. */
	static const char key[] = "gsession\x82";
	const uint8_t *at = answer;

	while (memcmp(at, key, sizeof(key) - 1) != 0) {
		at++;
		zassert_true(at < &answer[answer_size - sizeof(key)], "There is no session");
	}
	at += sizeof(key) - 1;
	/* The head of a number has 1 byte. From 24 on, 1, 2, 4 or 8 bytes follow. */
	at += *at < 0x18 || *at > 0x1b ? 1 : 1 + (1 << (*at - 0x18));

	return *at < 24 ? *at : at[1];
}

static bool resumed(void)
{
	static const char key[] = "gresumed";
	const uint8_t *at = answer;

	while (memcmp(at, key, sizeof(key) - 1) != 0) {
		at++;
		zassert_true(at < &answer[answer_size - sizeof(key)], "This is not a hello");
	}

	return at[sizeof(key) - 1] == 0xf5;
}

static struct message resume_message(uint32_t count)
{
	struct message message =
		MESSAGE(0x82, 0x00, 0xa3, 0x67, 'v', 'e', 'r', 's', 'i', 'o', 'n', 0x01, 0x66, 'c',
			'l', 'i', 'e', 'n', 't', 0x61, 'x', 0x66, 'r', 'e', 's', 'u', 'm', 'e',
			0x82, 0x1b, 0, 0, 0, 0, 0, 0, 0, 0, 0x18, 0);

	sys_put_be64(boot_number_get(), &message.data[message.size - 10]);
	zassert_true(count < 256);
	/* The service also accepts the longer form of a small number. */
	message.data[message.size - 1] = (uint8_t)count;

	return message;
}

static int connect_to(const char *host)
{
	struct net_sockaddr_storage storage = {0};
	struct net_sockaddr_in6 *address6 = (struct net_sockaddr_in6 *)&storage;
	struct net_sockaddr_in *address4 = (struct net_sockaddr_in *)&storage;
	net_socklen_t size;
	int sock;

	if (IS_ENABLED(CONFIG_NET_IPV6)) {
		address6->sin6_family = NET_AF_INET6;
		address6->sin6_port = net_htons(CONFIG_RPC_TCP_PORT);
		zassert_equal(zsock_inet_pton(NET_AF_INET6, host, &address6->sin6_addr), 1);
		size = sizeof(*address6);
	} else {
		address4->sin_family = NET_AF_INET;
		address4->sin_port = net_htons(CONFIG_RPC_TCP_PORT);
		zassert_equal(zsock_inet_pton(NET_AF_INET, host, &address4->sin_addr), 1);
		size = sizeof(*address4);
	}
	sock = zsock_socket(storage.ss_family, NET_SOCK_STREAM, NET_IPPROTO_TCP);
	zassert_true(sock >= 0, "socket: %d", errno);
	/* A large answer goes to the client in parts. */
	zassert_ok(zsock_setsockopt(sock, ZSOCK_SOL_SOCKET, ZSOCK_SO_RCVBUF, &(int){400},
				    sizeof(int)));
	if (zsock_connect(sock, (struct net_sockaddr *)&storage, size) < 0) {
		(void)zsock_close(sock);
		return -1;
	}

	return sock;
}

static int connect_client(void)
{
	int sock = connect_to(CONFIG_RPC_TCP_HOST);

	zassert_true(sock >= 0, "connect: %d", errno);

	return sock;
}

static void close_client(int *sock)
{
	if (*sock >= 0) {
		(void)zsock_close(*sock);
		*sock = -1;
	}
}

/* Return false if the connection is closed. */
static bool send_part(int sock, const uint8_t *data, size_t size)
{
	ssize_t sent;

	while (size > 0) {
		sent = zsock_send(sock, data, size, 0);
		if (sent < 0) {
			return false;
		}
		data += sent;
		size -= sent;
	}

	return true;
}

static void send_message(int sock, const struct message *message)
{
	zassert_true(send_part(sock, message->data, message->size), "send: %d", errno);
}

/* Read some bytes. Return 0 if the device closed the connection. */
static int read_bytes(int sock, uint8_t *data, size_t size, int timeout_ms)
{
	struct zsock_pollfd event = {.fd = sock, .events = ZSOCK_POLLIN};
	size_t received = 0;
	ssize_t got;

	while (received < size) {
		if (zsock_poll(&event, 1, timeout_ms) == 0) {
			return -ETIMEDOUT;
		}
		got = zsock_recv(sock, &data[received], size - received, 0);
		if (got <= 0) {
			return 0;
		}
		received += got;
	}

	return size;
}

/* Read a message, and return its first two bytes. */
static int read_answer_in(int sock, int timeout_ms)
{
	uint8_t head[4];
	int rc = read_bytes(sock, head, sizeof(head), timeout_ms);

	if (rc <= 0) {
		return rc;
	}
	answer_size = sys_get_be32(head);
	zassert_between_inclusive(answer_size, 2, sizeof(answer), "%u", (uint32_t)answer_size);
	zassert_equal(read_bytes(sock, answer, answer_size, TIMEOUT_MS), answer_size);

	return sys_get_be16(answer);
}

static int read_answer(int sock)
{
	return read_answer_in(sock, TIMEOUT_MS);
}

static uint32_t open_session(int *sock)
{
	*sock = connect_client();
	send_message(*sock, &open_message);
	zassert_equal(read_answer(*sock), HELLO);
	zassert_false(resumed());

	return session_count();
}

/* Return true if the session continues. */
static bool resume_on(int sock, uint32_t session)
{
	struct message message = resume_message(session);

	send_message(sock, &message);
	zassert_equal(read_answer(sock), HELLO);

	return resumed();
}

static bool resume_session(int *sock, uint32_t session)
{
	*sock = connect_client();

	return resume_on(*sock, session);
}

static void expect_call(int sock, uint8_t id)
{
	struct message message = call_message("count", id);

	send_message(sock, &message);
	zassert_equal(read_answer(sock), RESULT);
	zassert_equal(answer_id(), id);
}

static void before_test(void *fixture)
{
	ARG_UNUSED(fixture);

	close_client(&first);
	close_client(&second);
	wait_ms = 0;
	/* The session of the last test ends. */
	k_msleep(LOST_MS + 2 * INTERVAL_MS);
	runs = 0;
	atomic_clear(&lost_count);
	atomic_clear(&bye_count);
}

/* ---- Tests ---- */

ZTEST(rpc_tcp, test_session)
{
	(void)open_session(&first);
	/*
	 * This application has no file VERSION, thus only the option can give a version. The text
	 * is the key "app" with its length in front.
	 */
	zassert_equal(contains("\x63\x61pp"), sizeof(CONFIG_RPC_APP_VERSION) > 1);
	zassert_true(contains(CONFIG_RPC_APP_VERSION));
	expect_call(first, 1);
	send_message(first, &alive_message);
	zassert_equal(read_answer(first), ALIVE);
	send_message(first, &bye_message);
	zassert_equal(read_answer(first), BYE);
	zassert_equal(read_answer(first), 0, "The device closes the connection");
	zassert_equal(atomic_get(&bye_count), 1);
	zassert_equal(runs, 1);
}

ZTEST(rpc_tcp, test_small_pieces)
{
	struct message message = call_message("count", 1);

	first = connect_client();
	for (size_t i = 0; i < open_message.size; i++) {
		zassert_true(send_part(first, &open_message.data[i], 1));
		k_msleep(1);
	}
	zassert_equal(read_answer(first), HELLO);
	for (size_t i = 0; i < message.size; i++) {
		zassert_true(send_part(first, &message.data[i], 1));
		k_msleep(1);
	}
	zassert_equal(read_answer(first), RESULT);
}

ZTEST(rpc_tcp, test_many_messages_in_one_piece)
{
	static uint8_t data[1024];
	struct message message;
	size_t size = open_message.size;

	memcpy(data, open_message.data, size);
	for (int id = 0; id < 20; id++) {
		message = call_message("count", id);
		memcpy(&data[size], message.data, message.size);
		size += message.size;
	}
	first = connect_client();
	/* The last message is cut, and its end comes later. */
	zassert_true(send_part(first, data, size - 3));
	zassert_equal(read_answer(first), HELLO);
	for (int id = 0; id < 19; id++) {
		zassert_equal(read_answer(first), RESULT);
		zassert_equal(answer_id(), id);
	}
	zassert_true(send_part(first, &data[size - 3], 3));
	zassert_equal(read_answer(first), RESULT);
	zassert_equal(runs, 20);
}

/* The answer has nearly the size of the longest message. */
ZTEST(rpc_tcp, test_large_answers)
{
	struct message message;

	(void)open_session(&first);
	for (int id = 100; id < 120; id++) {
		message = call_message("large", id);
		send_message(first, &message);
		zassert_equal(read_answer(first), RESULT);
		zassert_true(answer_size > 900);
		for (size_t i = 0; i < 900; i++) {
			zassert_equal(answer[answer_size - 900 + i], (uint8_t)i);
		}
	}
}

ZTEST(rpc_tcp, test_wrong_lengths)
{
	static const uint32_t lengths[] = {0, CONFIG_RPC_MESSAGE_SIZE + 1, INT32_MAX, UINT32_MAX};
	uint8_t head[4];
	int64_t start;

	ARRAY_FOR_EACH(lengths, i) {
		first = connect_client();
		start = k_uptime_get();
		sys_put_be32(lengths[i], head);
		zassert_true(send_part(first, head, sizeof(head)));
		zassert_equal(read_answer(first), 0, "%u", lengths[i]);
		/* It is not the limit for a silent connection. */
		zassert_true(k_uptime_get() - start < INTERVAL_MS / 2);
		close_client(&first);
	}
}

/* A page in a browser can send any content to this port, but only inside of HTTP or TLS. */
ZTEST(rpc_tcp, test_web_page)
{
	static const char *const starts[] = {
		"GET / HTTP/1.1\r\nHost: localhost:8081\r\n\r\n",
		"POST / HTTP/1.1\r\nHost: localhost:8081\r\nContent-Length: 48\r\n\r\n",
		"OPTIONS / HTTP/1.1\r\nHost: localhost:8081\r\n\r\n",
		/* A hello of TLS with the versions 1.0 and 1.2 */
		"\x16\x03\x01\x02\x01\x01",
		"\x16\x03\x03\x02\x01\x01",
	};
	const struct message message = call_message("count", 1);
	static uint8_t data[256];
	size_t size;
	int64_t start;

	ARRAY_FOR_EACH(starts, i) {
		size = strlen(starts[i]);
		memcpy(data, starts[i], size);
		memcpy(&data[size], open_message.data, open_message.size);
		size += open_message.size;
		memcpy(&data[size], message.data, message.size);
		size += message.size;

		first = connect_client();
		start = k_uptime_get();
		zassert_true(send_part(first, data, size));
		zassert_equal(read_answer(first), 0, "Case %d", (int)i);
		/* It is not the limit for a silent connection. */
		zassert_true(k_uptime_get() - start < INTERVAL_MS / 2);
		close_client(&first);
	}
	zassert_equal(runs, 0);
	/* No session started. */
	(void)open_session(&first);
}

/* The same numbers in each run */
static uint32_t next_random(void)
{
	static uint32_t state = 769;

	state = state * 1103515245 + 12345;

	return state >> 16;
}

/* Correct messages, wrong ones and cut ones, in pieces with any size */
ZTEST(rpc_tcp, test_random_data)
{
	const struct message count_message = call_message("count", 1);
	const struct message *const known[] = {&open_message, &alive_message, &bye_message,
					       &count_message};
	static uint8_t data[512];
	const struct message *message;
	size_t size;
	size_t part;

	for (int round = 0; round < 200; round++) {
		size = 0;
		while (size < 300 && next_random() % 8 != 0) {
			message = known[next_random() % ARRAY_SIZE(known)];
			memcpy(&data[size], message->data, message->size);
			/* Change a byte, often in the length. */
			if (next_random() % 4 == 0) {
				data[size + next_random() % message->size] = next_random();
			}
			size += message->size;
		}
		size -= size > 0 ? next_random() % 4 : 0;

		first = connect_client();
		for (size_t at = 0; at < size; at += part) {
			part = MIN(1 + next_random() % 40, size - at);
			if (!send_part(first, &data[at], part)) {
				break;
			}
			if (next_random() % 4 == 0) {
				k_msleep(1);
			}
		}
		close_client(&first);
	}

	k_msleep(LOST_MS + INTERVAL_MS);
	(void)open_session(&first);
	runs = 0;
	expect_call(first, 1);
	zassert_equal(runs, 1);
}

/* A connection that sends nothing, or not enough, ends after one interval. */
ZTEST(rpc_tcp, test_idle_connections)
{
	int64_t start;
	int more[4];
	uint32_t session;

	for (int size = 0; size <= 5; size += 5) {
		first = connect_client();
		start = k_uptime_get();
		zassert_true(send_part(first, open_message.data, size));
		zassert_equal(read_answer(first), 0);
		zassert_between_inclusive(k_uptime_get() - start, INTERVAL_MS / 2, INTERVAL_MS * 2);
		close_client(&first);
	}

	/* They take all places, but the client comes back before its session ends. */
	session = open_session(&first);
	ARRAY_FOR_EACH(more, i) {
		more[i] = connect_client();
	}
	close_client(&first);
	zassert_true(resume_session(&first, session));
	expect_call(first, 1);
	ARRAY_FOR_EACH(more, i) {
		(void)zsock_close(more[i]);
	}
}

ZTEST(rpc_tcp, test_second_client)
{
	(void)open_session(&first);
	for (int i = 0; i < 5; i++) {
		second = connect_client();
		send_message(second, &open_message);
		zassert_equal(read_answer(second), ERROR);
		/* The list, the kind, null, the code */
		zassert_equal(answer[3], ERROR_REFUSED);
		zassert_equal(read_answer(second), 0);
		close_client(&second);
		expect_call(first, i);
	}

	/* The first client can come back. A new connection must not get its place. */
	close_client(&first);
	k_msleep(INTERVAL_MS / 2);
	second = connect_client();
	send_message(second, &open_message);
	zassert_equal(read_answer(second), ERROR);
	zassert_equal(answer[3], ERROR_REFUSED);
	zassert_equal(atomic_get(&lost_count), 0);
}

/* The client does not wait for the answer. The next client comes at once. */
ZTEST(rpc_tcp, test_goodbye_without_waiting)
{
	for (int i = 1; i <= 30; i++) {
		(void)open_session(&first);
		send_message(first, &bye_message);
		if (i % 2 == 0) {
			k_msleep(1);
		}
		close_client(&first);
		k_msleep(i % 3);
	}
	(void)open_session(&first);
	expect_call(first, 1);
	zassert_equal(atomic_get(&bye_count), 30);
	zassert_equal(atomic_get(&lost_count), 0);
}

static K_THREAD_STACK_DEFINE(busy_stack, 2048);
static struct k_thread busy_thread;

static void use_cpu(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	k_busy_wait(LOST_MS * 3 / 2 * USEC_PER_MSEC);
}

/*
 * Other threads need the CPU for longer than the limit, but the client sends in time. When the
 * device continues, it must see the messages before it decides that the client is lost.
 */
ZTEST(rpc_tcp, test_busy_cpu)
{
	(void)open_session(&first);
	for (int i = 0; i < 3; i++) {
		/* The third time, a method runs at the start. */
		wait_ms = i == 2 ? INTERVAL_MS : 0;
		if (i == 2) {
			struct message message = call_message("count", 1);

			send_message(first, &message);
			k_msleep(INTERVAL_MS / 10);
		}
		k_thread_create(&busy_thread, busy_stack, K_THREAD_STACK_SIZEOF(busy_stack),
				use_cpu, NULL, NULL, NULL, K_PRIO_PREEMPT(0), 0, K_NO_WAIT);
		for (int j = 0; j < CONFIG_RPC_ALIVE_MISSED + 1; j++) {
			k_msleep(INTERVAL_MS * 3 / 4);
			send_message(first, &alive_message);
		}
		zassert_ok(k_thread_join(&busy_thread, K_MSEC(2 * LOST_MS)));
		if (i == 2) {
			zassert_equal(read_answer(first), RESULT);
		}
		for (int j = 0; j < CONFIG_RPC_ALIVE_MISSED + 1; j++) {
			zassert_equal(read_answer(first), ALIVE);
		}
		zassert_equal(atomic_get(&lost_count), 0);
	}
}

/* The device does not know that the old connection is broken. */
ZTEST(rpc_tcp, test_back_on_a_new_connection)
{
	uint32_t session = open_session(&first);

	for (int i = 0; i < 6; i++) {
		int *old = i % 2 == 0 ? &first : &second;
		int *new = i % 2 == 0 ? &second : &first;

		zassert_true(resume_session(new, session));
		zassert_equal(read_answer(*old), 0, "The device closes the old connection");
		close_client(old);
		expect_call(*new, i);
	}
	zassert_equal(runs, 6);
	zassert_equal(atomic_get(&lost_count), 0);
}

ZTEST(rpc_tcp, test_lost)
{
	uint32_t session = open_session(&first);

	/* A client that is silent with an open connection */
	zassert_equal(read_answer(first), 0);
	zassert_equal(atomic_get(&lost_count), 1);
	zassert_false(resume_session(&second, session));
}

/* The connection breaks after each byte of a call, and before or after the answer. */
ZTEST(rpc_tcp, test_break_at_each_byte)
{
	uint32_t session = open_session(&first);
	struct message message;
	uint8_t id = 0;

	message = call_message("count", id);
	for (size_t size = 0; size <= message.size; size++) {
		id++;
		message = call_message("count", id);
		zassert_true(send_part(first, message.data, size));
		if (size % 2 == 0) {
			k_msleep(2);
		}
		close_client(&first);

		zassert_true(resume_session(&first, session), "%d bytes", (int)size);
		/* The client does not know if the method ran, so it sends the call again. */
		expect_call(first, id);
		zassert_equal(runs, id, "%d bytes", (int)size);
	}
	zassert_equal(atomic_get(&lost_count), 0);
}

/* The client gets no answer for some time, thus it connects again while the method runs. */
ZTEST(rpc_tcp, test_back_during_a_slow_method)
{
	uint32_t session = open_session(&first);
	struct message message = call_message("count", 1);

	wait_ms = LOST_MS * 3 / 2;
	send_message(first, &message);
	k_msleep(2 * INTERVAL_MS);
	zassert_true(resume_session(&second, session));
	wait_ms = 0;
	expect_call(second, 1);
	zassert_equal(runs, 1);
	zassert_equal(atomic_get(&lost_count), 0);
}

/*
 * A method runs for a very long time. The client follows the rules: it connects again after 2
 * intervals without a message, and again if hello does not come in 5 intervals. The device sees all
 * these connections only after the method. If the network is broken, it does not see their end.
 */
static void check_very_slow_method(bool close_old)
{
	int socks[12];
	int count = 1;
	uint32_t session = open_session(&socks[0]);
	struct message resume = resume_message(session);
	struct message message = call_message("count", 100);
	int64_t start = k_uptime_get();
	int limit = 2 * INTERVAL_MS;
	bool open = true;

	runs = 0;
	wait_ms = 12 * INTERVAL_MS;
	send_message(socks[0], &message);
	while (true) {
		int kind = read_answer_in(socks[count - 1], limit);

		if (kind == RESULT) {
			break;
		} else if (kind == HELLO) {
			zassert_true(resumed());
			open = true;
			limit = 2 * INTERVAL_MS;
			send_message(socks[count - 1], &message);
			continue;
		}
		zassert_equal(kind, open || kind != 0 ? -ETIMEDOUT : 0);
		zassert_true(count < ARRAY_SIZE(socks));
		if (close_old) {
			close_client(&socks[count - 1]);
		}
		socks[count] = connect_client();
		send_message(socks[count], &resume);
		count++;
		open = false;
		limit = 5 * INTERVAL_MS;
	}
	TC_PRINT("%d connections, answer after %d ms\n", count, (int)(k_uptime_get() - start));
	zassert_true(count >= 3);
	zassert_equal(answer_id(), 100);
	zassert_equal(runs, 1);
	zassert_equal(atomic_get(&lost_count), 0);

	wait_ms = 0;
	expect_call(socks[count - 1], 101);
	send_message(socks[count - 1], &bye_message);
	zassert_equal(read_answer(socks[count - 1]), BYE);
	for (int i = 0; i < count; i++) {
		close_client(&socks[i]);
	}
	zassert_equal(atomic_get(&lost_count), 0);
}

ZTEST(rpc_tcp, test_very_slow_method)
{
	check_very_slow_method(true);
	check_very_slow_method(false);
}

/*
 * The second connection exists already when the method starts. The method runs for longer than such
 * a connection can be silent.
 */
ZTEST(rpc_tcp, test_message_waits_during_a_slow_method)
{
	uint32_t session = open_session(&first);
	struct message message = call_message("count", 1);

	second = connect_client();
	k_msleep(INTERVAL_MS / 10);
	wait_ms = 3 * INTERVAL_MS;
	send_message(first, &message);
	k_msleep(INTERVAL_MS / 10);
	zassert_true(resume_on(second, session));
	wait_ms = 0;
	expect_call(second, 1);
	zassert_equal(runs, 1);
}

/* A client asks for much, but does not read the answers. */
ZTEST(rpc_tcp, test_client_does_not_read)
{
	uint32_t session = open_session(&first);
	struct message message;
	int64_t start = k_uptime_get();
	int id;

	for (id = 24; id < 200; id++) {
		message = call_message("large", id);
		if (zsock_send(first, message.data, message.size, ZSOCK_MSG_DONTWAIT) !=
		    message.size) {
			break;
		}
		k_msleep(5);
	}
	TC_PRINT("%d calls in %d ms\n", id - 24, (int)(k_uptime_get() - start));
	/* The device gives this connection up, but the session continues. */
	k_msleep(INTERVAL_MS);
	zassert_equal(atomic_get(&lost_count), 0);
	zassert_true(resume_session(&second, session));
	expect_call(second, 1);
}

/* The server uses only the address of the option. */
ZTEST(rpc_tcp, test_other_address)
{
	struct net_if *interface = net_if_get_first_by_type(&NET_L2_GET_NAME(DUMMY));
	struct net_in6_addr address6;
	struct net_in_addr address4;
	int sock;

	zassert_not_null(interface);
	if (IS_ENABLED(CONFIG_NET_IPV6)) {
		(void)zsock_inet_pton(NET_AF_INET6, "2001:db8::1", &address6);
		zassert_not_null(net_if_ipv6_addr_add(interface, &address6, NET_ADDR_MANUAL, 0));
		sock = connect_to("2001:db8::1");
		(void)net_if_ipv6_addr_rm(interface, &address6);
	} else {
		(void)zsock_inet_pton(NET_AF_INET, "192.0.2.1", &address4);
		zassert_not_null(net_if_ipv4_addr_add(interface, &address4, NET_ADDR_MANUAL, 0));
		sock = connect_to("192.0.2.1");
		(void)net_if_ipv4_addr_rm(interface, &address4);
	}
	zassert_true(sock < 0, "Another machine can control this device");
	first = connect_client();
}

/* These tests use more connections than a small device has. */
static void *skip_with_few_connections(void)
{
	if (CONFIG_NET_TCP_TIME_WAIT_DELAY > 0) {
		ztest_test_skip();
	}

	return NULL;
}

ZTEST_SUITE(rpc_tcp, NULL, skip_with_few_connections, before_test, NULL, NULL);

/*
 * Two other clients want the device. The device refuses them, and each one tries again after 1 s.
 * The client with the session loses its connection again and again.
 */
ZTEST(rpc_tcp_limits, test_two_refused_clients)
{
	uint32_t session = open_session(&first);

	for (int i = 1; i <= 60; i++) {
		if (i % 5 == 0) {
			second = connect_client();
			send_message(second, &open_message);
			zassert_equal(read_answer(second), ERROR, "Step %d", i);
			zassert_equal(answer[3], ERROR_REFUSED);
			zassert_equal(read_answer(second), 0);
			close_client(&second);
		}
		if (i % 12 == 0) {
			close_client(&first);
			zassert_true(resume_session(&first, session), "Step %d", i);
		}
		send_message(first, &alive_message);
		zassert_equal(read_answer(first), ALIVE);
		k_msleep(100);
	}
	zassert_equal(atomic_get(&lost_count), 0);
}

ZTEST_SUITE(rpc_tcp_limits, NULL, NULL, before_test, NULL, NULL);
