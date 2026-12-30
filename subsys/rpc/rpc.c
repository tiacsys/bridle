/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One thread does all work: it handles the messages of all links one after the other, runs the
 * methods, sends the answers, and decides when a client is lost. The threads of the transports wait
 * in rpc_link_receive() until their message is done.
 */

#include <errno.h>
#include <stdarg.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include <bridle/boot_number.h>
#include <bridle/rpc/rpc.h>
#include <bridle/rpc/transport.h>

#if defined(RPC_VERSION_FILE)
#include <zephyr/app_version.h>
#endif

#include "rpc_cbor.h"
#include "rpc_message.h"

LOG_MODULE_REGISTER(rpc, CONFIG_RPC_LOG_LEVEL);

#define PROTOCOL_VERSION 1

/* The version of the application, see CONFIG_RPC_APP_VERSION. An empty text means none. */
#if defined(RPC_VERSION_FILE)
#define BUILD_VERSION_TEXT APP_VERSION_STRING
#elif defined(RPC_BUILD_VERSION)
#define BUILD_VERSION_TEXT RPC_BUILD_VERSION
#else
#define BUILD_VERSION_TEXT ""
#endif

#define LOST_MS (CONFIG_RPC_ALIVE_INTERVAL_MS * CONFIG_RPC_ALIVE_MISSED)

/* The first number of a message, see rpc.cddl */
enum {
	MESSAGE_OPEN,
	MESSAGE_HELLO,
	MESSAGE_CALL,
	MESSAGE_RESULT,
	MESSAGE_ERROR,
	MESSAGE_DESCRIBE,
	MESSAGE_DESCRIPTION,
	MESSAGE_ALIVE,
	MESSAGE_BYE,
	MESSAGE_EVENT,
};

/* The name "rpc" belongs to the service. A group with this name is an error of the linker. */
const uint8_t rpc_group_rpc;

/* ---- Work for the thread ---- */

enum request_kind {
	REQUEST_MESSAGE,
	REQUEST_LINK_CLOSED,
	REQUEST_CLAIM_CHANGED,
};

struct request {
	/* For the kernel */
	void *reserved;
	enum request_kind kind;
	struct rpc_link *link;
	uint8_t *message;
	size_t size;
	int result;
	struct k_sem done;
};

static K_FIFO_DEFINE(requests);
/* The request that the thread handles now, or NULL */
static struct request *current;

static struct request claim_changed = {.kind = REQUEST_CLAIM_CHANGED};
/* Set while claim_changed is in the queue */
static atomic_t claim_queued;

/* ---- Session ---- */

/* The claims that a client knows, as in the message */
struct known_claim {
	bool taken;
	/* NULL if all groups are blocked */
	const struct rpc_group *free;
	char reason[CONFIG_RPC_REASON_SIZE];
};

static struct {
	bool active;
	/* NULL while the connection is broken */
	struct rpc_link *link;
	/* Number of the session */
	uint32_t count;
	/* The client is lost at this uptime in milliseconds. */
	int64_t deadline;
	struct known_claim claim;
	/* The last answer with an id, for a client that did not get it */
	bool has_answer;
	uint32_t answer_id;
	const uint8_t *answer;
	size_t answer_size;
} session;

static uint8_t answer_buffer[CONFIG_RPC_MESSAGE_SIZE];

/*
 * For all other messages. The longest ones are hello and the event of a claim. Both have fixed
 * parts with less than 200 bytes, this includes the name of a group.
 */
static uint8_t notice_buffer[200 + sizeof(CONFIG_RPC_DEVICE_NAME) + sizeof(CONFIG_RPC_APP_VERSION) +
			     sizeof(BUILD_VERSION_TEXT) + CONFIG_RPC_REASON_SIZE];
BUILD_ASSERT(sizeof(notice_buffer) <= CONFIG_RPC_MESSAGE_SIZE,
	     "The name of the device or the version of the application is too long");

/* The first bytes of a description: list, kind, id and head of the byte string */
#define DESCRIPTION_HEAD 10

/* A name of a parameter comes back in an error. A client can send a very long one. */
#define WRONG_SIZE 64

static uint32_t item_count;
static uint32_t description_checksum;

static uint8_t params_buffer[CONFIG_RPC_DATA_SIZE] __aligned(8);
static uint8_t result_buffer[CONFIG_RPC_DATA_SIZE] __aligned(8);
static struct rpc_call call;

/* ---- Claims ---- */

/*
 * The thread holds the mutex while a method or the listeners run, so that no claim starts in the
 * middle. The lock protects the list, and is held only for a short time.
 */
static K_MUTEX_DEFINE(running);
static struct k_spinlock claim_lock;
static sys_slist_t claims = SYS_SLIST_STATIC_INIT(&claims);

static void report_claims(void)
{
	if (atomic_cas(&claim_queued, 0, 1)) {
		k_fifo_put(&requests, &claim_changed);
	}
}

void rpc_claim_take(struct rpc_claim *claim, const char *format, ...)
{
	char reason[CONFIG_RPC_REASON_SIZE];
	va_list args;

	va_start(args, format);
	(void)vsnprintk(reason, sizeof(reason), format, args);
	va_end(args);

	(void)k_mutex_lock(&running, K_FOREVER);
	K_SPINLOCK(&claim_lock) {
		memcpy(claim->reason, reason, sizeof(reason));
		if (!claim->taken) {
			claim->taken = true;
			sys_slist_append(&claims, &claim->node);
		}
	}
	(void)k_mutex_unlock(&running);

	report_claims();
}

void rpc_claim_release(struct rpc_claim *claim)
{
	K_SPINLOCK(&claim_lock) {
		if (claim->taken) {
			claim->taken = false;
			(void)sys_slist_find_and_remove(&claims, &claim->node);
		}
	}

	report_claims();
}

/* Find the oldest claim that blocks a group. Copy the reason if there is a buffer for it. */
static bool find_claim(const struct rpc_group *group, char *reason, size_t size)
{
	struct rpc_claim *claim;
	bool found = false;

	K_SPINLOCK(&claim_lock) {
		SYS_SLIST_FOR_EACH_CONTAINER(&claims, claim, node) {
			if (claim->free != group) {
				found = true;
				if (reason != NULL) {
					strncpy(reason, claim->reason, size - 1);
					reason[size - 1] = '\0';
				}
				break;
			}
		}
	}

	return found;
}

bool rpc_claim_blocks(const struct rpc_group *group)
{
	return find_claim(group, NULL, 0);
}

static void get_claim(struct known_claim *known)
{
	struct rpc_claim *claim;

	memset(known, 0, sizeof(*known));
	K_SPINLOCK(&claim_lock) {
		SYS_SLIST_FOR_EACH_CONTAINER(&claims, claim, node) {
			if (!known->taken) {
				known->taken = true;
				known->free = claim->free;
				strcpy(known->reason, claim->reason);
			} else if (known->free != claim->free) {
				/* Each claim blocks the group of the other one. */
				known->free = NULL;
			}
		}
	}
}

/* ---- Send ---- */

/* The service does not use this link any more. The client can come back on another one. */
static void drop_link(struct rpc_link *link)
{
	link->transport->close(link);
	if (session.link == link) {
		session.link = NULL;
	}
	if (current != NULL && current->link == link) {
		current->result = -ENOTCONN;
	}
}

static void transmit(struct rpc_link *link, const uint8_t *message, size_t size)
{
	int rc = link->transport->send(link, message, size);

	if (rc != 0) {
		LOG_DBG("Cannot send (%d)", rc);
		drop_link(link);
	}
}

static struct rpc_cbor_writer start_message(uint8_t *buffer, size_t size, size_t count, int kind)
{
	struct rpc_cbor_writer writer = {.at = buffer, .end = buffer + size};

	rpc_cbor_put_list(&writer, count);
	rpc_cbor_put_integer(&writer, kind);

	return writer;
}

static struct rpc_cbor_writer start_notice(size_t count, int kind)
{
	return start_message(notice_buffer, sizeof(notice_buffer), count, kind);
}

static void send_notice(struct rpc_link *link, const struct rpc_cbor_writer *writer)
{
	__ASSERT_NO_MSG(!writer->full);
	transmit(link, notice_buffer, writer->at - notice_buffer);
}

/* An error that does not belong to a call */
static void send_error(struct rpc_link *link, enum rpc_error error, const char *text)
{
	struct rpc_cbor_writer writer = start_notice(5, MESSAGE_ERROR);

	rpc_cbor_put_null(&writer);
	rpc_cbor_put_integer(&writer, error);
	rpc_cbor_put_string(&writer, text);
	rpc_cbor_put_null(&writer);
	send_notice(link, &writer);
}

/* Send an error, and close the connection. */
static void refuse(struct rpc_link *link, enum rpc_error error, const char *text)
{
	send_error(link, error, text);
	drop_link(link);
}

static void write_claim(struct rpc_cbor_writer *writer, const struct known_claim *claim)
{
	if (!claim->taken) {
		rpc_cbor_put_null(writer);
		return;
	}
	rpc_cbor_put_map(writer, 2);
	rpc_cbor_put_string(writer, "reason");
	rpc_cbor_put_string(writer, claim->reason);
	rpc_cbor_put_string(writer, "free");
	if (claim->free != NULL) {
		rpc_cbor_put_string(writer, claim->free->name);
	} else {
		rpc_cbor_put_null(writer);
	}
}

/* Tell the client about the claims, if it does not know them already. */
static void send_claim(void)
{
	struct rpc_cbor_writer writer;
	struct known_claim claim;

	if (session.link == NULL) {
		return;
	}
	get_claim(&claim);
	if (claim.taken == session.claim.taken && claim.free == session.claim.free &&
	    strcmp(claim.reason, session.claim.reason) == 0) {
		return;
	}
	session.claim = claim;

	writer = start_notice(4, MESSAGE_EVENT);
	rpc_cbor_put_string(&writer, "rpc");
	rpc_cbor_put_string(&writer, "claim");
	write_claim(&writer, &session.claim);
	send_notice(session.link, &writer);
}

/* ---- Start and end of a session ---- */

static void restart_time(void)
{
	session.deadline = k_uptime_get() + LOST_MS;
}

/* The link stays open. */
static void end_session(enum rpc_end end)
{
	session.active = false;
	session.link = NULL;
	session.has_answer = false;
	LOG_INF("%s", end == RPC_END_BYE ? "The client said goodbye" : "The client is lost");

	(void)k_mutex_lock(&running, K_FOREVER);
	STRUCT_SECTION_FOREACH(rpc_listener, listener) {
		listener->ended(end);
	}
	(void)k_mutex_unlock(&running);
}

static void put_key(struct rpc_cbor_writer *writer, const char *key, uint64_t value)
{
	rpc_cbor_put_string(writer, key);
	rpc_cbor_put_unsigned(writer, value);
}

static void send_hello(bool resumed)
{
	const char *version =
		sizeof(CONFIG_RPC_APP_VERSION) > 1 ? CONFIG_RPC_APP_VERSION : BUILD_VERSION_TEXT;
	struct rpc_cbor_writer writer = start_notice(2, MESSAGE_HELLO);

	get_claim(&session.claim);
	rpc_cbor_put_map(&writer, version[0] != '\0' ? 11 : 10);
	put_key(&writer, "version", PROTOCOL_VERSION);
	rpc_cbor_put_string(&writer, "device");
	rpc_cbor_put_string(&writer, CONFIG_RPC_DEVICE_NAME);
	if (version[0] != '\0') {
		rpc_cbor_put_string(&writer, "app");
		rpc_cbor_put_string(&writer, version);
	}
	rpc_cbor_put_string(&writer, "session");
	rpc_cbor_put_list(&writer, 2);
	rpc_cbor_put_unsigned(&writer, boot_number_get());
	rpc_cbor_put_unsigned(&writer, session.count);
	rpc_cbor_put_string(&writer, "resumed");
	rpc_cbor_put_bool(&writer, resumed);
	put_key(&writer, "checksum", description_checksum);
	put_key(&writer, "items", item_count);
	put_key(&writer, "size", CONFIG_RPC_MESSAGE_SIZE);
	put_key(&writer, "interval", CONFIG_RPC_ALIVE_INTERVAL_MS);
	put_key(&writer, "missed", CONFIG_RPC_ALIVE_MISSED);
	rpc_cbor_put_string(&writer, "claim");
	write_claim(&writer, &session.claim);
	send_notice(session.link, &writer);
}

/*
 * A client can send any characters in its name. In the log, they must not control the terminal.
 * This also replaces the control characters with two bytes, U+0080 to U+009F.
 */
static void make_printable(char *text)
{
	for (uint8_t *at = (uint8_t *)text; *at != '\0'; at++) {
		if (at[0] == 0xc2 && at[1] < 0xa0) {
			at[1] = '?';
			at[0] = '?';
		} else if (at[0] < ' ' || at[0] == 0x7f) {
			at[0] = '?';
		}
	}
}

struct open {
	bool has_version;
	uint64_t version;
	char *client;
	bool has_resume;
	uint64_t boot;
	uint64_t count;
};

static bool is_key(const struct rpc_cbor_item *item, const char *name)
{
	return item->type == RPC_CBOR_TEXT && item->size == strlen(name) &&
	       memcmp(item->data, name, item->size) == 0;
}

static bool read_unsigned(struct rpc_cbor_reader *reader, uint64_t *value)
{
	struct rpc_cbor_item item;

	if (!rpc_cbor_read(reader, &item) ||
	    (item.type != RPC_CBOR_INTEGER && item.type != RPC_CBOR_HUGE) || item.integer < 0) {
		return false;
	}
	/* No valid number is that large. */
	*value = item.type == RPC_CBOR_HUGE ? UINT64_MAX : item.integer;

	return true;
}

/* Another version can have other keys, thus the first step looks only for the version. */
static bool find_version(struct rpc_cbor_reader reader, size_t count, uint64_t *version)
{
	struct rpc_cbor_item key;

	for (size_t i = 0; i < count; i++) {
		struct rpc_cbor_reader start = reader;

		(void)rpc_cbor_read(&reader, &key);
		if (is_key(&key, "version")) {
			return read_unsigned(&reader, version);
		}
		/* A key can be a list too. */
		reader = start;
		(void)rpc_cbor_skip(&reader);
		(void)rpc_cbor_skip(&reader);
	}

	return false;
}

static bool read_open(struct rpc_cbor_reader *reader, size_t count, struct open *open)
{
	struct rpc_cbor_reader start;
	struct rpc_cbor_item key;
	struct rpc_cbor_item item;

	*open = (struct open){0};
	for (size_t i = 0; i < count; i++) {
		start = *reader;
		(void)rpc_cbor_read(reader, &key);
		if (is_key(&key, "client")) {
			(void)rpc_cbor_read(reader, &item);
			if (item.type != RPC_CBOR_TEXT || !rpc_cbor_is_text(&item)) {
				return false;
			}
			open->client = rpc_cbor_terminate(&item);
			make_printable(open->client);
		} else if (is_key(&key, "resume")) {
			(void)rpc_cbor_read(reader, &item);
			if (item.type != RPC_CBOR_LIST || item.size != 2 ||
			    !read_unsigned(reader, &open->boot) ||
			    !read_unsigned(reader, &open->count)) {
				return false;
			}
			open->has_resume = true;
		} else {
			*reader = start;
			(void)rpc_cbor_skip(reader);
			(void)rpc_cbor_skip(reader);
		}
	}

	return open->client != NULL;
}

/* Return false if the message is not a valid open. */
static bool handle_open(struct rpc_link *link, struct rpc_cbor_reader *reader, size_t count)
{
	struct open open;
	uint64_t version;
	char text[80];
	bool resumed;

	if (!find_version(*reader, count, &version)) {
		return false;
	}
	if (version != PROTOCOL_VERSION) {
		snprintk(text, sizeof(text), "This device has version %d", PROTOCOL_VERSION);
		refuse(link, RPC_ERROR_VERSION, text);
		return true;
	}
	if (!read_open(reader, count, &open)) {
		return false;
	}

	resumed = session.active && open.has_resume && open.boot == boot_number_get() &&
		  open.count == session.count;
	if (session.active && !resumed) {
		if (session.link != link) {
			int left = (int)MAX(session.deadline - k_uptime_get(), 0);

			if (session.link != NULL) {
				snprintk(text, sizeof(text),
					 "Another client is connected, or it is lost in %d ms",
					 left);
			} else {
				snprintk(text, sizeof(text),
					 "Another client can come back for %d ms", left);
			}
			LOG_WRN("Refused %.40s", open.client);
			refuse(link, RPC_ERROR_REFUSED, text);
			return true;
		}
		/* A client that started again on the same serial line */
		end_session(RPC_END_LOST);
	}

	if (session.link != NULL && session.link != link) {
		/* The client is faster than the end of its old connection. */
		drop_link(session.link);
	}
	if (!session.active) {
		session.active = true;
		session.count++;
	}
	session.link = link;
	restart_time();
	LOG_INF("Client %.40s, session %u%s", open.client, session.count, resumed ? " again" : "");
	send_hello(resumed);

	return true;
}

/* ---- Answers with an id ---- */

/* Keep the answer, so that the client can ask for it again. */
static void send_answer(struct rpc_link *link, uint32_t id, const uint8_t *answer, size_t size)
{
	session.has_answer = true;
	session.answer_id = id;
	session.answer = answer;
	session.answer_size = size;
	transmit(link, answer, size);
}

static struct rpc_cbor_writer start_answer(size_t count, int kind, uint32_t id)
{
	struct rpc_cbor_writer writer =
		start_message(answer_buffer, sizeof(answer_buffer), count, kind);

	rpc_cbor_put_unsigned(&writer, id);

	return writer;
}

int rpc_fail(struct rpc_call *call, enum rpc_error error, const char *wrong, const char *format,
	     ...)
{
	va_list args;

	/* The first codes are for the session. A client must not get them from a method. */
	if (error < RPC_ERROR_NO_METHOD || error > RPC_ERROR_TOO_LARGE) {
		error = RPC_ERROR_FAILED;
	}
	call->error = error;
	call->wrong = wrong;
	call->wrong_size = wrong != NULL ? strlen(wrong) : 0;
	va_start(args, format);
	(void)vsnprintk(call->text, sizeof(call->text), format, args);
	va_end(args);

	return -ECANCELED;
}

static void send_call_error(struct rpc_link *link, uint32_t id)
{
	struct rpc_cbor_writer writer = start_answer(5, MESSAGE_ERROR, id);

	rpc_cbor_put_integer(&writer, call.error);
	rpc_cbor_put_string(&writer, call.text);
	if (call.wrong != NULL) {
		rpc_cbor_put_text(&writer, call.wrong, MIN(call.wrong_size, WRONG_SIZE));
	} else {
		rpc_cbor_put_null(&writer);
	}
	__ASSERT_NO_MSG(!writer.full);
	send_answer(link, id, answer_buffer, writer.at - answer_buffer);
}

/* ---- Calls ---- */

static bool same(const struct rpc_cbor_item *item, const char *name)
{
	return item->size == strlen(name) && memcmp(item->data, name, item->size) == 0;
}

static const struct rpc_method *find_method(const struct rpc_cbor_item *group,
					    const struct rpc_cbor_item *name)
{
	STRUCT_SECTION_FOREACH(rpc_method, method) {
		if (same(name, method->name) && same(group, method->group->name)) {
			return method;
		}
	}

	return NULL;
}

static enum rpc_error error_of(int rc)
{
	switch (rc) {
	case -EINVAL:
		return RPC_ERROR_BAD_PARAM;
	case -ERANGE:
		return RPC_ERROR_OUT_OF_RANGE;
	case -EBUSY:
		return RPC_ERROR_BUSY;
	case -ENOENT:
	case -ESRCH:
		return RPC_ERROR_NOT_FOUND;
	case -EPERM:
		return RPC_ERROR_BAD_STATE;
	default:
		return RPC_ERROR_FAILED;
	}
}

static void run_method(const struct rpc_method *method)
{
	int64_t start = k_uptime_get();
	int64_t time;
	int rc;

	memset(result_buffer, 0, method->result_size);
	rc = method->run(&call, params_buffer, result_buffer);
	if (rc == 0) {
		call.error = 0;
	} else if (call.error == 0) {
		(void)rpc_fail(&call, error_of(rc), NULL, "Error %d", rc);
	}

	time = k_uptime_get() - start;
	if (CONFIG_RPC_METHOD_TIME_MS > 0 && time > CONFIG_RPC_METHOD_TIME_MS) {
		LOG_WRN("%s.%s needed %d ms", method->group->name, method->name, (int)time);
	}
}

static void handle_call(struct rpc_link *link, uint32_t id, const struct rpc_cbor_item *group,
			const struct rpc_cbor_item *name, struct rpc_cbor_reader *reader,
			size_t count)
{
	const struct rpc_method *method = find_method(group, name);
	struct rpc_cbor_writer writer;

	call.error = 0;
	call.wrong = NULL;
	if (method == NULL) {
		(void)rpc_fail(&call, RPC_ERROR_NO_METHOD, NULL, "There is no method %.*s.%.*s",
			       (int)MIN(group->size, WRONG_SIZE), group->data,
			       (int)MIN(name->size, WRONG_SIZE), name->data);
		send_call_error(link, id);
		return;
	}

	/* No claim starts between this check and the end of the method. */
	(void)k_mutex_lock(&running, K_FOREVER);
	if (method->access == RPC_CONTROLS &&
	    find_claim(method->group, call.text, sizeof(call.text))) {
		call.error = RPC_ERROR_BUSY;
	} else if (rpc_read_params(&call, method, reader, count, params_buffer)) {
		run_method(method);
	}
	(void)k_mutex_unlock(&running);

	if (call.error == 0) {
		writer = start_answer(3, MESSAGE_RESULT, id);
		rpc_write_result(&writer, method, result_buffer);
		if (!writer.full) {
			send_answer(link, id, answer_buffer, writer.at - answer_buffer);
			return;
		}
		(void)rpc_fail(&call, RPC_ERROR_TOO_LARGE, NULL, "The result is too large");
	}
	send_call_error(link, id);
}

/* ---- Description ---- */

/* Write an item behind the space for the head of the message. Return its size, or 0. */
static size_t write_item(const struct rpc_group *group, const struct rpc_method *method)
{
	struct rpc_cbor_writer writer = {
		.at = answer_buffer + DESCRIPTION_HEAD,
		.end = answer_buffer + sizeof(answer_buffer),
	};

	rpc_write_item(&writer, group, method);

	return writer.full ? 0 : writer.at - answer_buffer - DESCRIPTION_HEAD;
}

/* Each group comes before its methods. */
static bool find_item(uint64_t index, const struct rpc_group **found_group,
		      const struct rpc_method **found_method)
{
	STRUCT_SECTION_FOREACH(rpc_group, group) {
		*found_group = group;
		*found_method = NULL;
		if (index-- == 0) {
			return true;
		}
		STRUCT_SECTION_FOREACH(rpc_method, method) {
			if (method->group != group) {
				continue;
			}
			*found_method = method;
			if (index-- == 0) {
				return true;
			}
		}
	}

	return false;
}

static void handle_describe(struct rpc_link *link, uint32_t id, uint64_t index)
{
	const struct rpc_group *group;
	const struct rpc_method *method;
	struct rpc_cbor_writer writer;
	uint8_t head[DESCRIPTION_HEAD];
	size_t head_size;
	size_t size;

	if (!find_item(index, &group, &method)) {
		(void)rpc_fail(&call, RPC_ERROR_NOT_FOUND, NULL, "There are only %u items",
			       item_count);
		send_call_error(link, id);
		return;
	}
	size = write_item(group, method);
	if (size == 0) {
		(void)rpc_fail(&call, RPC_ERROR_TOO_LARGE, NULL,
			       "The description of %s.%s is too large", group->name,
			       method != NULL ? method->name : "");
		send_call_error(link, id);
		return;
	}

	/* The head can be shorter than its space. Then the message starts later. */
	writer = start_message(head, sizeof(head), 3, MESSAGE_DESCRIPTION);
	rpc_cbor_put_unsigned(&writer, id);
	rpc_cbor_put_bytes_head(&writer, size);
	head_size = writer.at - head;
	memcpy(&answer_buffer[DESCRIPTION_HEAD - head_size], head, head_size);
	send_answer(link, id, &answer_buffer[DESCRIPTION_HEAD - head_size], head_size + size);
}

static void check_description(void)
{
	const struct rpc_group *group;
	const struct rpc_method *method;
	size_t size;

	while (find_item(item_count, &group, &method)) {
		if (method != NULL) {
			rpc_check_method(method);
		}
		size = write_item(group, method);
		if (size == 0) {
			LOG_ERR("The description of %s%s%s is longer than a message", group->name,
				method != NULL ? "." : "", method != NULL ? method->name : "");
		}
		description_checksum = crc32_ieee_update(description_checksum,
							 &answer_buffer[DESCRIPTION_HEAD], size);
		item_count++;
	}
}

/* ---- Messages ---- */

struct message {
	int64_t kind;
	uint32_t id;
	struct rpc_cbor_item group;
	struct rpc_cbor_item method;
	uint64_t index;
	/* Number of entries in the map that follows */
	size_t count;
};

static bool read_text_item(struct rpc_cbor_reader *reader, struct rpc_cbor_item *item)
{
	return rpc_cbor_read(reader, item) && item->type == RPC_CBOR_TEXT;
}

static bool read_map(struct rpc_cbor_reader *reader, size_t *count)
{
	struct rpc_cbor_item item;

	*count = 0;
	if (!rpc_cbor_read(reader, &item) || item.type != RPC_CBOR_MAP) {
		return false;
	}
	*count = item.size;

	return true;
}

/* The names of all parameters must be texts. */
static bool check_names(struct rpc_cbor_reader reader, size_t count)
{
	struct rpc_cbor_item name;

	for (size_t i = 0; i < count; i++) {
		if (!read_text_item(&reader, &name) || !rpc_cbor_skip(&reader)) {
			return false;
		}
	}

	return true;
}

static bool read_id(struct rpc_cbor_reader *reader, uint32_t *id)
{
	uint64_t value;

	if (!read_unsigned(reader, &value) || value > UINT32_MAX) {
		return false;
	}
	*id = (uint32_t)value;

	return true;
}

/* Read the message up to its map. Return false if it does not match the schema. */
static bool read_message(struct rpc_cbor_reader *reader, struct message *message)
{
	struct rpc_cbor_reader all = *reader;
	struct rpc_cbor_item list;
	struct rpc_cbor_item kind;

	if (!rpc_cbor_skip(&all) || all.at != all.end || !rpc_cbor_read(reader, &list) ||
	    list.type != RPC_CBOR_LIST || list.size == 0 || !rpc_cbor_read(reader, &kind) ||
	    kind.type != RPC_CBOR_INTEGER) {
		return false;
	}

	message->kind = kind.integer;
	switch (message->kind) {
	case MESSAGE_OPEN:
		return list.size == 2 && read_map(reader, &message->count);
	case MESSAGE_CALL:
		return list.size == 5 && read_id(reader, &message->id) &&
		       read_text_item(reader, &message->group) &&
		       read_text_item(reader, &message->method) &&
		       read_map(reader, &message->count) && check_names(*reader, message->count);
	case MESSAGE_DESCRIBE:
		return list.size == 3 && read_id(reader, &message->id) &&
		       read_unsigned(reader, &message->index);
	case MESSAGE_ALIVE:
	case MESSAGE_BYE:
		return list.size == 1;
	default:
		return false;
	}
}

static void handle_malformed(struct rpc_link *link)
{
	if (link == session.link) {
		send_error(link, RPC_ERROR_MALFORMED, "Not a message");
	} else {
		/* This is not a client. An answer can confuse it. */
		LOG_WRN("Closed a connection that is not from a client");
		drop_link(link);
	}
}

/* A message of the client that has the session */
static void handle_session(struct rpc_link *link, struct message *message,
			   struct rpc_cbor_reader *reader)
{
	struct rpc_cbor_writer writer;

	switch (message->kind) {
	case MESSAGE_ALIVE:
		writer = start_notice(1, MESSAGE_ALIVE);
		send_notice(link, &writer);
		return;
	case MESSAGE_BYE:
		/* After this answer, the client knows that all listeners returned. */
		end_session(RPC_END_BYE);
		writer = start_notice(1, MESSAGE_BYE);
		send_notice(link, &writer);
		drop_link(link);
		return;
	default:
		break;
	}

	if (session.has_answer && session.answer_id == message->id) {
		LOG_DBG("Answer %u again", message->id);
		transmit(link, session.answer, session.answer_size);
	} else if (message->kind == MESSAGE_CALL) {
		handle_call(link, message->id, &message->group, &message->method, reader,
			    message->count);
	} else {
		handle_describe(link, message->id, message->index);
	}
}

static void handle_message(struct rpc_link *link, uint8_t *data, size_t size)
{
	struct rpc_cbor_reader reader = {.at = data, .end = data + size};
	struct message message;

	if (size > CONFIG_RPC_MESSAGE_SIZE || !read_message(&reader, &message)) {
		handle_malformed(link);
	} else if (message.kind == MESSAGE_OPEN) {
		if (!handle_open(link, &reader, message.count)) {
			handle_malformed(link);
		}
	} else if (link == session.link) {
		handle_session(link, &message, &reader);
	} else {
		refuse(link, RPC_ERROR_CLOSED, "Send open first");
	}
}

static void handle_request(struct request *request)
{
	struct rpc_link *link = request->link;
	bool own;

	switch (request->kind) {
	case REQUEST_MESSAGE:
		own = link == session.link;
		current = request;
		handle_message(link, request->message, request->size);
		current = NULL;
		/* A client that was refused must not make the session of the other one longer. */
		if (session.active && (own || link == session.link)) {
			restart_time();
		}
		break;
	case REQUEST_LINK_CLOSED:
		if (session.link == link) {
			session.link = NULL;
		}
		break;
	case REQUEST_CLAIM_CHANGED:
		/* From here on, a change needs a new request. */
		(void)atomic_clear(&claim_queued);
		send_claim();
		return;
	}
	k_sem_give(&request->done);
}

static void rpc_thread(void *p1, void *p2, void *p3)
{
	struct request *request;
	k_timeout_t timeout;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	check_description();

	while (true) {
		timeout = session.active ? K_MSEC(MAX(session.deadline - k_uptime_get(), 0))
					 : K_FOREVER;
		request = k_fifo_get(&requests, timeout);
		if (request != NULL) {
			handle_request(request);
		} else if (session.active && k_uptime_get() >= session.deadline &&
			   k_fifo_is_empty(&requests)) {
			/* If a message waits, the client is not lost, only the CPU is slow. */
			if (session.link != NULL) {
				drop_link(session.link);
			}
			end_session(RPC_END_LOST);
		}
	}
}

/* It starts after all services are ready, because it calls their functions for limits. */
K_THREAD_DEFINE(rpc, CONFIG_RPC_STACK_SIZE, rpc_thread, NULL, NULL, NULL,
		K_PRIO_PREEMPT(CONFIG_RPC_THREAD_PRIORITY), 0, 0);

/* ---- Transports ---- */

static int wait_for(struct request *request)
{
	(void)k_sem_init(&request->done, 0, 1);
	k_fifo_put(&requests, request);
	(void)k_sem_take(&request->done, K_FOREVER);

	return request->result;
}

int rpc_link_receive(struct rpc_link *link, uint8_t *message, size_t size)
{
	struct request request = {
		.kind = REQUEST_MESSAGE,
		.link = link,
		.message = message,
		.size = size,
	};

	return wait_for(&request);
}

void rpc_link_closed(struct rpc_link *link)
{
	struct request request = {.kind = REQUEST_LINK_CLOSED, .link = link};

	(void)wait_for(&request);
}
