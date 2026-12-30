/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* For strnlen() */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <math.h>
#include <string.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/sys/slist.h>

#include <bridle/telemetry/telemetry.h>

#include "telemetry_message.h"
#include "telemetry_poll.h"

LOG_MODULE_REGISTER(telemetry, CONFIG_TELEMETRY_LOG_LEVEL);

/*
 * The sources write into blocks. A block is always in one place only:
 *
 *   free -> open (one for each group) -> ready -> the reader -> free
 *
 * The lock protects these places, the buffer for events, and the states. All work under the lock
 * is short, because a source can be an interrupt. The reader makes its messages without the lock.
 */
static struct k_spinlock lock;

struct telemetry_block {
	sys_snode_t node;
	const struct telemetry_group *group;
	/* Samples of the group that were lost before this block */
	struct telemetry_loss lost;
	/* Time of the first sample */
	uint64_t at;
	/* The reader gets the block at this time, also if it is not full. */
	int64_t due;
	uint16_t count;
	uint8_t data[CONFIG_TELEMETRY_BLOCK_SIZE];
};

static struct telemetry_block blocks[CONFIG_TELEMETRY_BLOCK_COUNT];
static sys_slist_t free_blocks;
static sys_slist_t ready_blocks;

enum record_type {
	RECORD_EVENT,
	RECORD_LOST,
};

/* In the buffer for events, the texts follow: source, kind and value. */
struct record {
	/* Time of the event, or of the first lost event */
	uint64_t at;
	union {
		int64_t integer;
		float real;
		bool boolean;
		/* Time of the last lost event */
		uint64_t last;
	};
	union {
		uint16_t text_length;
		/* Number of lost events */
		uint32_t lost;
	};
	uint8_t type;
	uint8_t value_type;
	uint8_t source_length;
	uint8_t kind_length;
};

BUILD_ASSERT(sizeof(struct record) == 24, "Correct the help of TELEMETRY_EVENT_BUFFER_SIZE");
BUILD_ASSERT(CONFIG_TELEMETRY_EVENT_BUFFER_SIZE / 2 >= 2 * sizeof(struct record) +
							       2 * CONFIG_TELEMETRY_NAME_SIZE +
							       CONFIG_TELEMETRY_TEXT_SIZE,
	     "The longest event does not fit into half of CONFIG_TELEMETRY_EVENT_BUFFER_SIZE");
/* An event or a block needs less than 48 bytes in addition to its data. */
BUILD_ASSERT(CONFIG_TELEMETRY_MESSAGE_SIZE >=
		     48 + MAX(CONFIG_TELEMETRY_BLOCK_SIZE,
			      2 * CONFIG_TELEMETRY_NAME_SIZE + CONFIG_TELEMETRY_TEXT_SIZE),
	     "The longest message does not fit into CONFIG_TELEMETRY_MESSAGE_SIZE");

RING_BUF_DECLARE(events, CONFIG_TELEMETRY_EVENT_BUFFER_SIZE);
/*
 * Events cannot use this last part, so that many of them do not push out the changes of
 * states. Rare events can use one half of it, but never the last quarter of the buffer.
 */
#define EVENT_RESERVE (CONFIG_TELEMETRY_EVENT_BUFFER_SIZE / 2)
#define RARE_RESERVE  (CONFIG_TELEMETRY_EVENT_BUFFER_SIZE / 4)
/* Events that were lost after the last one in the buffer */
static struct telemetry_loss lost_events;

/* The number of the last reader. Its session ends when it is closed. */
static uint32_t session;
/* The reader is open. Only then the sources keep data. */
static bool active;
/* From telemetry_open() until the end of telemetry_close() */
static bool busy;
/* The thread in telemetry_read(), or NULL */
static k_tid_t reading;
static bool hello_sent;
/* The reader knows all states: from hello, or from the events directly after it. */
static bool states_sent;
/* Wakes the reader. An extra signal is harmless. */
static K_SEM_DEFINE(wake, 0, 1);
/* The reader left telemetry_read() after a close. An extra signal is harmless here too. */
static K_SEM_DEFINE(left, 0, 1);

/* How often telemetry_close() looks if the thread of the reader still exists */
#define CLOSE_INTERVAL K_MSEC(10)

/* Only the thread in telemetry_read() uses this. */
static struct telemetry_event_copy event_copy;

static void add_loss(struct telemetry_loss *loss, uint64_t first, uint64_t last, uint32_t count)
{
	if (loss->count == 0) {
		loss->first = first;
	}
	loss->last = last;
	loss->count = count > UINT32_MAX - loss->count ? UINT32_MAX : loss->count + count;
}

/* Take the report of a loss, thus the reader gets it one time. */
static struct telemetry_loss take_loss(struct telemetry_loss *loss)
{
	struct telemetry_loss taken = *loss;

	loss->count = 0;

	return taken;
}

static size_t sample_size(const struct telemetry_group *group)
{
	return group->channel_count * TELEMETRY_TYPE_SIZE(group->type);
}

static bool in_time(const struct telemetry_block *block, uint64_t at)
{
	uint32_t period = block->group->period_us;
	uint64_t expected = block->at + (uint64_t)block->count * period;
	uint64_t difference = at > expected ? at - expected : expected - at;

	return difference <= MIN(CONFIG_TELEMETRY_TOLERANCE_US, period / 2);
}

/* The open block of a group is ready for the reader. */
static void finish_block(const struct telemetry_group *group)
{
	sys_slist_append(&ready_blocks, &group->data->open->node);
	group->data->open = NULL;
}

static struct telemetry_block *open_block(const struct telemetry_group *group, uint64_t at)
{
	sys_snode_t *node = sys_slist_get(&free_blocks);
	struct telemetry_block *block;

	if (node == NULL) {
		return NULL;
	}

	block = CONTAINER_OF(node, struct telemetry_block, node);
	block->group = group;
	block->lost = take_loss(&group->data->lost);
	block->at = at;
	block->due = k_uptime_ticks() + k_ms_to_ticks_ceil64(CONFIG_TELEMETRY_BLOCK_TIME_MS);
	block->count = 0;
	group->data->open = block;

	return block;
}

/* Only for the reader with the number "only", or for each reader if it is 0. */
static void put_samples(uint32_t only, const struct telemetry_group *group, uint64_t at,
			const void *samples, size_t count)
{
	const uint8_t *next = samples;
	const size_t size = sample_size(group);
	const size_t capacity = CONFIG_TELEMETRY_BLOCK_SIZE / size;
	bool news = false;

	while (count > 0) {
		k_spinlock_key_t key = k_spin_lock(&lock);
		struct telemetry_block *block = group->data->open;
		size_t part;

		if (!active || (only != 0 && only != session)) {
			k_spin_unlock(&lock, key);
			return;
		}
		if (block != NULL && !in_time(block, at)) {
			finish_block(group);
			block = NULL;
			news = true;
		}
		if (block == NULL) {
			block = open_block(group, at);
			news = true;
		}
		if (block == NULL) {
			add_loss(&group->data->lost, at,
				 at + (uint64_t)(count - 1) * group->period_us, count);
			k_spin_unlock(&lock, key);
			break;
		}
		part = MIN(count, capacity - block->count);
		memcpy(&block->data[block->count * size], next, part * size);
		block->count += part;
		if (block->count == capacity) {
			finish_block(group);
			news = true;
		}
		k_spin_unlock(&lock, key);

		next += part * size;
		at += (uint64_t)part * group->period_us;
		count -= part;
	}

	if (news) {
		k_sem_give(&wake);
	}
}

void telemetry_samples(const struct telemetry_group *group, uint64_t at, const void *samples,
		       size_t count)
{
	put_samples(0, group, at, samples, count);
}

#ifdef CONFIG_TELEMETRY_POLL
void telemetry_session_samples(uint32_t only, const struct telemetry_group *group, uint64_t at,
			       const void *sample)
{
	put_samples(only, group, at, sample, 1);
}

uint32_t telemetry_reader_session(void)
{
	uint32_t open = 0;

	K_SPINLOCK(&lock) {
		open = active ? session : 0;
	}

	return open;
}

void telemetry_session_schedule(uint32_t only, struct k_work_q *queue,
				struct k_work_delayable *work, k_timeout_t timeout)
{
	K_SPINLOCK(&lock) {
		if (active && only == session) {
			int rc = k_work_reschedule_for_queue(queue, work, timeout);

			__ASSERT(rc >= 0, "Cannot schedule the polled groups: %d", rc);
			ARG_UNUSED(rc);
		}
	}
}
#endif /* CONFIG_TELEMETRY_POLL */

/* Put an event into the buffer, and leave some space free. The lock is held. Return false if the
 * event is lost.
 */
static bool put_event(uint64_t at, const char *source, const char *kind,
		      const struct telemetry_value *value, size_t text_length, size_t reserve)
{
	struct record record = {
		.at = at,
		.type = RECORD_EVENT,
		.value_type = value->type,
		.source_length = strnlen(source, CONFIG_TELEMETRY_NAME_SIZE),
		.kind_length = strnlen(kind, CONFIG_TELEMETRY_NAME_SIZE),
	};
	size_t size = sizeof(record) + record.source_length + record.kind_length;

	switch (value->type) {
	case TELEMETRY_VALUE_TEXT:
		record.text_length = text_length;
		size += text_length;
		break;
	case TELEMETRY_VALUE_INTEGER:
		record.integer = value->integer;
		break;
	case TELEMETRY_VALUE_REAL:
		record.real = value->real;
		break;
	case TELEMETRY_VALUE_BOOLEAN:
		record.boolean = value->boolean;
		break;
	default:
		break;
	}

	/* The report of a loss comes before the next event. */
	if (lost_events.count > 0) {
		size += sizeof(record);
	}
	if (ring_buf_space_get(&events) < size + reserve) {
		add_loss(&lost_events, at, at, 1);
		return false;
	}
	if (lost_events.count > 0) {
		struct telemetry_loss lost = take_loss(&lost_events);
		struct record report = {
			.at = lost.first,
			.last = lost.last,
			.lost = lost.count,
			.type = RECORD_LOST,
		};

		(void)ring_buf_put(&events, (const uint8_t *)&report, sizeof(report));
	}
	(void)ring_buf_put(&events, (const uint8_t *)&record, sizeof(record));
	(void)ring_buf_put(&events, (const uint8_t *)source, record.source_length);
	(void)ring_buf_put(&events, (const uint8_t *)kind, record.kind_length);
	if (value->type == TELEMETRY_VALUE_TEXT) {
		(void)ring_buf_put(&events, (const uint8_t *)value->text, text_length);
	}

	return true;
}

static size_t text_length(const struct telemetry_value *value)
{
	return value->type == TELEMETRY_VALUE_TEXT
		       ? strnlen(value->text, CONFIG_TELEMETRY_TEXT_SIZE)
		       : 0;
}

static void add_event(uint64_t at, const char *source, const char *kind,
		      struct telemetry_value value, size_t reserve)
{
	size_t length = text_length(&value);
	bool news = false;

	K_SPINLOCK(&lock) {
		if (active) {
			(void)put_event(at, source, kind, &value, length, reserve);
			news = true;
		}
	}
	if (news) {
		k_sem_give(&wake);
	}
}

void telemetry_event(uint64_t at, const char *source, const char *kind,
		     struct telemetry_value value)
{
	add_event(at, source, kind, value, EVENT_RESERVE);
}

void telemetry_event_rare(uint64_t at, const char *source, const char *kind,
			  struct telemetry_value value)
{
	add_event(at, source, kind, value, RARE_RESERVE);
}

static bool is_equal(const struct telemetry_state_data *data, const struct telemetry_value *value,
		     size_t length)
{
	if (data->value.type != value->type) {
		return false;
	}

	switch (value->type) {
	case TELEMETRY_VALUE_TEXT:
		return data->length == length && memcmp(data->text, value->text, length) == 0;
	case TELEMETRY_VALUE_INTEGER:
		return data->value.integer == value->integer;
	case TELEMETRY_VALUE_REAL:
		/* NaN is not equal to itself, but it is no change. */
		return data->value.real == value->real ||
		       (isnan(data->value.real) && isnan(value->real));
	case TELEMETRY_VALUE_BOOLEAN:
		return data->value.boolean == value->boolean;
	default:
		return true;
	}
}

void telemetry_state_set(const struct telemetry_state *state, uint64_t at,
			 struct telemetry_value value)
{
	struct telemetry_state_data *data = state->data;
	size_t length = text_length(&value);
	bool news = false;

	K_SPINLOCK(&lock) {
		if (is_equal(data, &value, length)) {
			K_SPINLOCK_BREAK;
		}
		data->at = at;
		data->value = value;
		data->length = length;
		if (length > 0) {
			memcpy(data->text, value.text, length);
		}
		/* Before the hello message has this state, the message will have the new value. */
		if (active && data->session == session) {
			data->behind =
				!put_event(at, state->source, state->kind, &value, length, 0);
			news = true;
		}
	}
	if (news) {
		k_sem_give(&wake);
	}
}

static void copy_text(char *to, size_t *length, const char *from, size_t size)
{
	*length = strnlen(from, size);
	memcpy(to, from, *length);
}

/* Copy the current value of a state. The lock is held. */
static void copy_state(const struct telemetry_state *state, struct telemetry_event_copy *copy)
{
	const struct telemetry_state_data *data = state->data;

	copy->at = data->at;
	copy->value = data->value;
	copy->text_length = data->length;
	memcpy(copy->text, data->text, data->length);
	copy_text(copy->source, &copy->source_length, state->source, sizeof(copy->source));
	copy_text(copy->kind, &copy->kind_length, state->kind, sizeof(copy->kind));
}

/* The reader gets this state now. From now on, it gets each change as an event. */
static void send_state(const struct telemetry_state *state)
{
	state->data->session = session;
	state->data->behind = false;
}

/* The hello message takes a state, if there is enough space. */
static bool get_state(const struct telemetry_state *state, size_t space,
		      struct telemetry_event_copy *copy)
{
	bool fits = false;

	K_SPINLOCK(&lock) {
		copy_state(state, copy);
		if (telemetry_event_size(copy) <= space) {
			send_state(state);
			fits = true;
		}
	}

	return fits;
}

/* Take the next event from the buffer. The lock is held. */
static void take_event(const struct record *record, struct telemetry_event_copy *copy)
{
	copy->at = record->at;
	copy->value.type = record->value_type;
	copy->source_length = record->source_length;
	copy->kind_length = record->kind_length;
	copy->text_length = 0;
	switch (record->value_type) {
	case TELEMETRY_VALUE_TEXT:
		copy->text_length = record->text_length;
		break;
	case TELEMETRY_VALUE_INTEGER:
		copy->value.integer = record->integer;
		break;
	case TELEMETRY_VALUE_REAL:
		copy->value.real = record->real;
		break;
	case TELEMETRY_VALUE_BOOLEAN:
		copy->value.boolean = record->boolean;
		break;
	default:
		break;
	}
	(void)ring_buf_get(&events, (uint8_t *)copy->source, copy->source_length);
	(void)ring_buf_get(&events, (uint8_t *)copy->kind, copy->kind_length);
	(void)ring_buf_get(&events, (uint8_t *)copy->text, copy->text_length);
}

enum item_type {
	ITEM_NONE,
	ITEM_HELLO,
	ITEM_BLOCK,
	ITEM_EVENT,
	ITEM_LOST,
};

/* The next message for the reader */
struct item {
	enum item_type type;
	struct telemetry_block *block;
	/* For lost samples, or NULL for lost events */
	const struct telemetry_group *group;
	struct telemetry_loss lost;
	/* If there is no message, an open block is due at this time. */
	int64_t due;
};

/* Make all open blocks ready that waited long enough. The lock is held. */
static void finish_old_blocks(struct item *item)
{
	int64_t now = k_uptime_ticks();

	STRUCT_SECTION_FOREACH(telemetry_group, group) {
		const struct telemetry_block *block = group->data->open;

		if (block == NULL) {
			continue;
		}
		if (block->due <= now) {
			finish_block(group);
		} else {
			item->due = MIN(item->due, block->due);
		}
	}
}

static void take_lost(struct item *item, const struct telemetry_group *group,
		      struct telemetry_loss *lost)
{
	item->type = ITEM_LOST;
	item->group = group;
	item->lost = take_loss(lost);
}

/* Take the next message. The lock is held.
 *
 * All blocks of a group stay in order, and all events too. Between them, the oldest one is first.
 */
static void take_item(struct item *item)
{
	struct telemetry_block *block;
	struct record record;
	sys_snode_t *node;

	item->type = ITEM_NONE;
	item->due = INT64_MAX;

	if (!hello_sent) {
		item->type = ITEM_HELLO;
		return;
	}

	/* The states that did not fit into hello */
	if (!states_sent) {
		STRUCT_SECTION_FOREACH(telemetry_state, state) {
			if (state->data->session != session) {
				copy_state(state, &event_copy);
				send_state(state);
				item->type = ITEM_EVENT;
				return;
			}
		}
		states_sent = true;
	}

	/* If the reader is late, the sources can fill their blocks. This saves blocks. */
	if (sys_slist_is_empty(&ready_blocks)) {
		finish_old_blocks(item);
	}

	node = sys_slist_peek_head(&ready_blocks);
	block = node == NULL ? NULL : CONTAINER_OF(node, struct telemetry_block, node);
	if (ring_buf_peek(&events, (uint8_t *)&record, sizeof(record)) == sizeof(record) &&
	    (block == NULL || record.at <= block->at)) {
		ring_buf_consume(&events, sizeof(record));
		if (record.type == RECORD_LOST) {
			item->type = ITEM_LOST;
			item->group = NULL;
			item->lost.first = record.at;
			item->lost.last = record.last;
			item->lost.count = record.lost;
		} else {
			item->type = ITEM_EVENT;
			take_event(&record, &event_copy);
		}
		return;
	}
	if (block != NULL) {
		if (block->lost.count > 0) {
			/* The block itself is the next message. */
			take_lost(item, block->group, &block->lost);
			return;
		}
		(void)sys_slist_get(&ready_blocks);
		item->type = ITEM_BLOCK;
		item->block = block;
		return;
	}

	/* All data was read. Report the losses that have no later event or block. */
	if (lost_events.count > 0) {
		take_lost(item, NULL, &lost_events);
		return;
	}
	STRUCT_SECTION_FOREACH(telemetry_group, group) {
		if (group->data->lost.count > 0) {
			take_lost(item, group, &group->data->lost);
			return;
		}
	}
	STRUCT_SECTION_FOREACH(telemetry_state, state) {
		if (state->data->behind) {
			state->data->behind = false;
			item->type = ITEM_EVENT;
			copy_state(state, &event_copy);
			return;
		}
	}
}

int telemetry_open(struct telemetry_reader *reader)
{
	int ret = -EBUSY;

	K_SPINLOCK(&lock) {
		if (busy) {
			/* Never close the other reader with a value from the stack. */
			if (reader->session != session) {
				reader->session = 0;
			}
			K_SPINLOCK_BREAK;
		}
		busy = true;
		/* 0 is a reader that was never open. */
		session = session == UINT32_MAX ? 1 : session + 1;
		reader->session = session;
		hello_sent = false;
		states_sent = false;
		active = true;
#ifdef CONFIG_TELEMETRY_POLL
		telemetry_poll_start();
#endif
		ret = 0;
	}

	return ret;
}

/* Make the message without the lock. */
static int encode_item(const struct item *item, uint8_t *buffer, size_t size)
{
	int ret;

	switch (item->type) {
	case ITEM_HELLO:
		ret = telemetry_encode_hello(buffer, size, get_state, &event_copy);
		if (ret < 0) {
			LOG_ERR("The first message is too long, "
				"set CONFIG_TELEMETRY_MESSAGE_SIZE to %zu",
				telemetry_hello_size(true));
		} else {
			hello_sent = true;
		}
		return ret;
	case ITEM_BLOCK:
		ret = telemetry_encode_block(buffer, size, item->block->group, item->block->at,
					     item->block->data,
					     item->block->count * sample_size(item->block->group));
		K_SPINLOCK(&lock) {
			sys_slist_append(&free_blocks, &item->block->node);
		}
		return ret;
	case ITEM_EVENT:
		return telemetry_encode_event(buffer, size, &event_copy);
	default:
		return telemetry_encode_lost(buffer, size, item->group, &item->lost);
	}
}

/* Check the reader, and take the next message. */
static int next_item(const struct telemetry_reader *reader, struct item *item)
{
	int ret = 0;

	K_SPINLOCK(&lock) {
		if (!active || reader->session != session) {
			ret = -ENOTCONN;
			K_SPINLOCK_BREAK;
		}
		take_item(item);
	}

	return ret;
}

static k_timeout_t wait_time(int64_t due, k_timepoint_t end)
{
	k_timeout_t timeout = sys_timepoint_timeout(end);
	int64_t ticks;

	if (due == INT64_MAX) {
		return timeout;
	}
	ticks = MAX(due - k_uptime_ticks(), 0);
	if (K_TIMEOUT_EQ(timeout, K_FOREVER) || ticks < timeout.ticks) {
		return K_TICKS(ticks);
	}

	return timeout;
}

int telemetry_read(struct telemetry_reader *reader, uint8_t *buffer, size_t size,
		   k_timeout_t timeout)
{
	k_timepoint_t end = sys_timepoint_calc(timeout);
	struct item item;
	bool closed = false;
	int ret = 0;

	if (size < CONFIG_TELEMETRY_MESSAGE_SIZE) {
		return -EINVAL;
	}

	K_SPINLOCK(&lock) {
		if (!active || reader->session != session) {
			ret = -ENOTCONN;
		} else if (reading != NULL) {
			ret = -EBUSY;
		} else {
			reading = k_current_get();
		}
	}
	if (ret != 0) {
		return ret;
	}

	while (true) {
		ret = next_item(reader, &item);
		if (ret != 0) {
			break;
		}
		if (item.type != ITEM_NONE) {
			ret = encode_item(&item, buffer, size);
			break;
		}
		if (sys_timepoint_expired(end)) {
			ret = -EAGAIN;
			break;
		}
		(void)k_sem_take(&wake, wait_time(item.due, end));
	}

	K_SPINLOCK(&lock) {
		reading = NULL;
		closed = !active;
	}
	if (closed) {
		/* telemetry_close() waits for this. */
		k_sem_give(&left);
	}

	return ret;
}

/* Discard all data. The lock is held, and no thread is in telemetry_read(). */
static void discard_data(void)
{
	STRUCT_SECTION_FOREACH(telemetry_group, group) {
		if (group->data->open != NULL) {
			finish_block(group);
		}
		group->data->lost.count = 0;
	}
	sys_slist_merge_slist(&free_blocks, &ready_blocks);
	ring_buf_reset(&events);
	lost_events.count = 0;
}

static void free_all_blocks(void)
{
	sys_slist_init(&free_blocks);
	ARRAY_FOR_EACH_PTR(blocks, block) {
		sys_slist_append(&free_blocks, &block->node);
	}
}

/* Close the session if no thread is in telemetry_read(). The lock is held. */
static bool finish_close(void)
{
	bool aborted = false;

	if (reading != NULL) {
		/* An aborted thread never leaves. The current thread is a new one in its place. */
		aborted = reading == k_current_get() || k_thread_join(reading, K_NO_WAIT) == 0;
		if (!aborted) {
			return false;
		}
	}

	discard_data();
	if (aborted) {
		/* The thread can have taken a block with it. */
		free_all_blocks();
		reading = NULL;
	}
	busy = false;

	return true;
}

void telemetry_close(struct telemetry_reader *reader)
{
	bool closed = false;
	uint32_t own = 0;

	/* During the waits below, another thread can close this reader and open it again. */
	K_SPINLOCK(&lock) {
		own = reader->session;
	}

	while (true) {
		K_SPINLOCK(&lock) {
			/* Another thread can close the same reader at the same time. */
			if (!busy || own != session) {
				closed = true;
				K_SPINLOCK_BREAK;
			}
			active = false;
			closed = finish_close();
		}
		if (closed) {
			break;
		}
		k_sem_give(&wake);
		(void)k_sem_take(&left, CLOSE_INTERVAL);
	}
}

static int init_blocks(void)
{
	free_all_blocks();

	return 0;
}

SYS_INIT(init_blocks, PRE_KERNEL_1, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);

/* The texts of the states change. Thus tell the developer now, and not when a text gets long. */
static int check_hello_size(void)
{
	size_t largest = telemetry_hello_size(true);

	if (telemetry_hello_size(false) > CONFIG_TELEMETRY_MESSAGE_SIZE) {
		LOG_ERR("The groups do not fit into the first message, "
			"set CONFIG_TELEMETRY_MESSAGE_SIZE to %zu",
			largest);
	} else if (largest > CONFIG_TELEMETRY_MESSAGE_SIZE) {
		LOG_WRN("Some states can follow after the first message, "
			"CONFIG_TELEMETRY_MESSAGE_SIZE=%zu has space for all",
			largest);
	}

	return 0;
}

SYS_INIT(check_hello_size, APPLICATION, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);
