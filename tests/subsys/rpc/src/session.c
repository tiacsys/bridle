/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Start and end of a session, and connections that break */

#include <string.h>

#include "client.h"
#include "services.h"

static uint8_t buffer[CONFIG_RPC_MESSAGE_SIZE];

/* Send a message to a service that closes the connection. */
static void send_refused(struct connection *connection, size_t size)
{
	zassert_equal(send_bytes(connection, buffer, size), -ENOTCONN);
	zassert_equal(atomic_get(&connection->closed), 1);
}

ZTEST(rpc, test_wrong_version)
{
	send_refused(&one, make_open(buffer, 2, NULL));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_general_error(RPC_ERROR_VERSION);
	/* The connection is free again. */
	break_connection(&one);
	open_session(&one);
}

/* A newer client can send keys that this device does not know, in any order. */
ZTEST(rpc, test_open_with_unknown_key)
{
	static const uint8_t open[] = {
		0x82, 0x00, 0xa3,                                  /* [0, { */
		0x63, 'n',  'e',  'w', 0xf5,                       /* "new": true */
		0x66, 'c',  'l',  'i', 'e',  'n', 't', 0x61, 'x',  /* "client": "x" */
		0x67, 'v',  'e',  'r', 's',  'i', 'o', 'n',  0x01, /* "version": 1 */
	};

	memcpy(buffer, open, sizeof(open));
	zassert_ok(send_bytes(&one, buffer, sizeof(open)));
	zassert_true(read_answer(&one, K_NO_WAIT));
	zassert_equal(answer.from_device_choice, from_device_hello_m_c);
}

ZTEST(rpc, test_call_before_open)
{
	send_refused(&one, make_call(buffer, 1, "heater", "off", NULL, 0));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_general_error(RPC_ERROR_CLOSED);
	zassert_equal(services.runs, 0);
}

/* For example a browser that connects to this port */
ZTEST(rpc, test_other_protocol)
{
	static const char request[] = "GET / HTTP/1.1\r\n\r\n";

	memcpy(buffer, request, sizeof(request));
	send_refused(&one, sizeof(request) - 1);
	zassert_false(read_answer(&one, K_NO_WAIT), "This is no client, it gets no answer");
}

ZTEST(rpc, test_second_client)
{
	open_session(&one);
	send_refused(&two, make_open(buffer, 1, NULL));
	zassert_true(read_answer(&two, K_NO_WAIT));
	expect_general_error(RPC_ERROR_REFUSED);

	/* The first client does not see it. */
	zassert_equal(atomic_get(&one.closed), 0);
	call_method(&one, "heater", "off");
	expect_result();
	zassert_equal(atomic_get(&lost_count), 0);
}

/* The device waits for the first client, thus the second one must try again later. */
ZTEST(rpc, test_second_client_after_a_broken_connection)
{
	struct session session;

	open_session(&one);
	session = answer.from_device_hello_m.map_session;
	break_connection(&one);
	send_refused(&two, make_open(buffer, 1, NULL));
	break_connection(&two);

	resume_session(&two, &session);
	zassert_true(answer.from_device_hello_m.map_resumed);
	zassert_equal(atomic_get(&lost_count), 0);
}

/* A second client that tries again and again must not keep the session of the first one alive. */
ZTEST(rpc, test_second_client_does_not_wait_forever)
{
	open_session(&one);
	break_connection(&one);
	for (int i = 0; i < 4; i++) {
		k_msleep(LOST_MS / 5);
		send_refused(&two, make_open(buffer, 1, NULL));
		break_connection(&two);
	}
	k_msleep(LOST_MS / 3);
	zassert_equal(atomic_get(&lost_count), 1);
	open_session(&two);
}

/* A session of another program is not a reason to end the current one. */
ZTEST(rpc, test_second_client_with_wrong_session)
{
	struct session session;
	struct session other;

	open_session(&one);
	session = answer.from_device_hello_m.map_session;
	for (int i = 0; i < 4; i++) {
		other = session;
		if (i == 0) {
			other.session_count--;
		} else if (i == 1) {
			/* The same count, but from another start of the device */
			other.session_boot++;
		} else if (i == 2) {
			other = (struct session){0};
		}
		/* The last one has no key "resume". */
		send_refused(&two, make_open(buffer, 1, i < 3 ? &other : NULL));
		zassert_true(read_answer(&two, K_NO_WAIT));
		expect_general_error(RPC_ERROR_REFUSED);
		break_connection(&two);
	}
	send_alive(&one);
}

ZTEST(rpc, test_signs_of_life)
{
	open_session(&one);
	for (int i = 0; i < 6; i++) {
		k_msleep(LOST_MS / 2);
		/* Each message counts, not only alive. */
		if (i % 2 == 0) {
			send_alive(&one);
		} else {
			call_method(&one, "heater", "state");
			expect_result();
		}
	}
	zassert_equal(atomic_get(&lost_count), 0);
}

ZTEST(rpc, test_lost_with_open_connection)
{
	open_session(&one);
	k_msleep(LOST_MS * 3 / 4);
	zassert_equal(atomic_get(&lost_count), 0);
	k_msleep(LOST_MS / 2);
	zassert_equal(atomic_get(&lost_count), 1);
	zassert_equal(atomic_get(&one.closed), 1);

	k_msleep(3 * LOST_MS);
	zassert_equal(atomic_get(&lost_count), 1, "The listener runs only once");
	zassert_equal(atomic_get(&bye_count), 0);
}

ZTEST(rpc, test_lost_with_closed_connection)
{
	open_session(&one);
	break_connection(&one);
	k_msleep(LOST_MS * 3 / 4);
	zassert_equal(atomic_get(&lost_count), 0, "The client can still come back");
	k_msleep(LOST_MS / 2);
	zassert_equal(atomic_get(&lost_count), 1);

	/* The next client gets a new session. */
	open_session(&two);
	zassert_equal(atomic_get(&lost_count), 1);
}

ZTEST(rpc, test_back_in_time)
{
	struct session session;

	open_session(&one);
	session = answer.from_device_hello_m.map_session;

	for (int i = 0; i < 4; i++) {
		struct connection *connection = i % 2 == 0 ? &two : &one;

		break_connection(i % 2 == 0 ? &one : &two);
		k_msleep(LOST_MS / 2);
		resume_session(connection, &session);
		zassert_true(answer.from_device_hello_m.map_resumed);
		zassert_mem_equal(&answer.from_device_hello_m.map_session, &session,
				  sizeof(session));
	}
	zassert_equal(atomic_get(&lost_count), 0);
	zassert_equal(atomic_get(&bye_count), 0);
}

/* The device does not know yet that the old connection is broken. */
ZTEST(rpc, test_back_before_the_old_connection_ends)
{
	open_session(&one);
	resume_session(&two, &answer.from_device_hello_m.map_session);
	zassert_true(answer.from_device_hello_m.map_resumed);
	zassert_equal(atomic_get(&one.closed), 1);

	/* The end of the old connection changes nothing. */
	break_connection(&one);
	call_method(&two, "heater", "off");
	expect_result();
	zassert_equal(atomic_get(&lost_count), 0);
}

ZTEST(rpc, test_back_too_late)
{
	struct session session;

	open_session(&one);
	session = answer.from_device_hello_m.map_session;
	break_connection(&one);
	k_msleep(LOST_MS + LOST_MS / 3);

	resume_session(&two, &session);
	zassert_false(answer.from_device_hello_m.map_resumed);
	zassert_not_equal(answer.from_device_hello_m.map_session.session_count,
			  session.session_count);
	zassert_equal(atomic_get(&lost_count), 1);
}

/* The client comes back shortly before and after the limit. There is no state between them. */
ZTEST(rpc, test_back_around_the_limit)
{
	int resumed = 0;
	struct session session;
	bool again;

	for (int i = -4; i <= 4; i++) {
		atomic_clear(&lost_count);
		open_session(&one);
		session = answer.from_device_hello_m.map_session;
		if (i % 2 == 0) {
			break_connection(&one);
		}
		k_msleep(LOST_MS + i * (int)k_ticks_to_ms_ceil32(1));
		resume_session(&two, &session);
		again = answer.from_device_hello_m.map_resumed;
		zassert_equal(atomic_get(&lost_count), again ? 0 : 1);
		resumed += again ? 1 : 0;

		call_method(&two, "heater", "off");
		expect_result();
		break_connection(&one);
		zassert_equal(send_bytes(&two, buffer, make_short(buffer, BYE)), -ENOTCONN);
		break_connection(&two);
		zassert_equal(atomic_get(&lost_count), again ? 0 : 1);
	}
	zassert_between_inclusive(resumed, 1, 8, "%d times", resumed);
	zassert_equal(atomic_get(&bye_count), 9);
}

/* On a serial line, a client that starts again uses the same link. */
ZTEST(rpc, test_open_again_on_the_same_connection)
{
	open_session(&one);
	open_session(&one);
	zassert_equal(atomic_get(&lost_count), 1);
	zassert_equal(atomic_get(&one.closed), 0);
	call_method(&one, "heater", "off");
	expect_result();
}

ZTEST(rpc, test_bye)
{
	open_session(&one);
	zassert_equal(send_bytes(&one, buffer, make_short(buffer, BYE)), -ENOTCONN);
	zassert_true(read_answer(&one, K_NO_WAIT));
	zassert_equal(answer.from_device_choice, from_device_bye_m_c);
	zassert_equal(atomic_get(&bye_count), 1);
	zassert_equal(atomic_get(&one.closed), 1);

	/* The next client does not wait. */
	open_session(&two);
	zassert_equal(atomic_get(&bye_count), 1);
	zassert_equal(atomic_get(&lost_count), 0);
}

/* The answer of a method gets lost. The client asks again, and the method runs only once. */
ZTEST(rpc, test_same_call_again)
{
	struct session session;
	size_t size;

	open_session(&one);
	session = answer.from_device_hello_m.map_session;
	size = make_call(buffer, 7, "script", "write",
			 ((const struct arg[]){INTEGER("offset", 0), BYTES("data", "abcd", 4)}), 2);

	one.broken = true;
	zassert_equal(send_bytes(&one, buffer, size), -ENOTCONN);
	zassert_equal(services.written, 4);

	last_id = 7;
	resume_session(&two, &session);
	for (int i = 0; i < 2; i++) {
		zassert_ok(send_bytes(&two, buffer, size));
		zassert_true(read_answer(&two, K_NO_WAIT));
		expect_result();
	}
	zassert_equal(services.runs, 1);

	/* A new call runs. */
	call_with(&two, "script", "write", INTEGER("offset", 4), BYTES("data", "ef", 2));
	expect_result();
	zassert_equal(services.written, 6);
}

/* An id of an old session means nothing. The id 0 is a number like all others. */
ZTEST(rpc, test_same_id_in_a_new_session)
{
	size_t size;

	for (int session = 1; session <= 2; session++) {
		open_session(&one);
		size = make_call(buffer, 0, "heater", "off", NULL, 0);
		for (int i = 0; i < 2; i++) {
			zassert_ok(send_bytes(&one, buffer, size));
			zassert_true(read_answer(&one, K_NO_WAIT));
			expect_result();
			zassert_equal(services.runs, session);
		}
	}
}

/* ---- Slow methods and listeners: a client is not lost if the service did not listen ---- */

static void take_long(void)
{
	k_msleep(2 * LOST_MS);
}

ZTEST(rpc, test_slow_method)
{
	services.off_hook = take_long;
	open_session(&one);
	call_method(&one, "heater", "off");
	expect_result();
	/* The time starts again after the method. */
	k_msleep(LOST_MS * 3 / 4);
	zassert_equal(atomic_get(&lost_count), 0);
	send_alive(&one);
	k_msleep(LOST_MS + LOST_MS / 3);
	zassert_equal(atomic_get(&lost_count), 1);
}

static K_THREAD_STACK_DEFINE(second_stack, 4096);
static struct k_thread second_thread;
static struct session second_session;
static uint8_t second_buffer[CONFIG_RPC_MESSAGE_SIZE];

static void come_back(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	/* The method runs now. */
	k_msleep(LOST_MS / 3);
	(void)send_bytes(&two, second_buffer, make_open(second_buffer, 1, &second_session));
}

/*
 * The client gets nothing during a slow method, thus it comes back on a second connection. Its
 * message waits, so the client is not lost. The first connection can be broken or not.
 */
static void check_back_during_a_slow_method(bool broken)
{
	services.runs = 0;
	services.off_hook = take_long;
	open_session(&one);
	one.broken = broken;
	second_session = answer.from_device_hello_m.map_session;
	k_thread_create(&second_thread, second_stack, K_THREAD_STACK_SIZEOF(second_stack),
			come_back, NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	zassert_equal(send_bytes(&one, buffer, make_call(buffer, 1, "heater", "off", NULL, 0)),
		      broken ? -ENOTCONN : 0);
	zassert_ok(k_thread_join(&second_thread, K_SECONDS(5)));

	zassert_true(read_answer(&two, SOON));
	zassert_equal(answer.from_device_choice, from_device_hello_m_c);
	zassert_true(answer.from_device_hello_m.map_resumed);
	zassert_equal(atomic_get(&lost_count), 0);
	/* The answer is still there, and the method ran only once. */
	last_id = 1;
	zassert_ok(send_bytes(&two, buffer, make_call(buffer, 1, "heater", "off", NULL, 0)));
	zassert_true(read_answer(&two, K_NO_WAIT));
	expect_result();
	zassert_equal(services.runs, 1);

	/* The first connection does not count any more. */
	zassert_equal(atomic_get(&one.closed), 1);
	zassert_equal(send_bytes(&one, buffer, make_short(buffer, ALIVE)), -ENOTCONN);
	break_connection(&one);
	send_alive(&two);
	zassert_equal(send_bytes(&two, buffer, make_short(buffer, BYE)), -ENOTCONN);
	break_connection(&two);
}

ZTEST(rpc, test_back_during_a_slow_method)
{
	check_back_during_a_slow_method(false);
	check_back_during_a_slow_method(true);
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

/* Another thread needs the CPU for longer than the limit. The message of the client waits. */
ZTEST(rpc, test_busy_cpu)
{
	open_session(&one);
	/* The service waits for the next message. */
	k_msleep(LOST_MS / 10);
	k_thread_create(&busy_thread, busy_stack, K_THREAD_STACK_SIZEOF(busy_stack), use_cpu, NULL,
			NULL, NULL, K_PRIO_PREEMPT(CONFIG_RPC_THREAD_PRIORITY - 1), 0, K_NO_WAIT);
	/* The limit is over, but the service did not run yet. */
	k_msleep(LOST_MS * 5 / 4);
	send_alive(&one);
	zassert_equal(atomic_get(&lost_count), 0);
	zassert_ok(k_thread_join(&busy_thread, K_SECONDS(5)));
}

ZTEST(rpc, test_slow_listener)
{
	listener_hook = take_long;
	open_session(&one);
	/* This ends the first session. The time of the second one starts after the listener. */
	open_session(&one);
	listener_hook = NULL;
	k_msleep(LOST_MS * 3 / 4);
	send_alive(&one);
	zassert_equal(atomic_get(&lost_count), 1);
}

static int runs_at_the_end;

static void look_at_runs(void)
{
	runs_at_the_end = services.runs;
}

/* The listener runs in the thread of the methods, after the last one. */
ZTEST(rpc, test_listener_thread)
{
	listener_hook = look_at_runs;
	open_session(&one);
	call_method(&one, "heater", "off");
	expect_result();
	open_session(&one);
	zassert_equal(runs_at_the_end, 1);
	zassert_not_null(listener_thread);
	zassert_equal(listener_thread, services.thread);
	zassert_not_equal(listener_thread, k_current_get());
}
