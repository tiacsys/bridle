/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Two threads and an interrupt publish as fast as they can while pages open and close. One
 * thread is more important than the UI thread, and the other one is less important.
 *
 * The time of the simulator only goes on while somebody waits. So everybody waits for a few
 * microseconds in the critical places, otherwise nobody would ever be interrupted there.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

#define ROUNDS  60
#define CHANGES 12

/* The UI thread is in between, or above both, see tests.yaml. */
#define URGENT_PRIORITY  5
#define RELAXED_PRIORITY 12

/* Much longer than Reins waits until it tries to read a busy channel again */
#define SETTLE_TIME K_MSEC(50)

#define MAGIC 0x600d600d

struct count {
	uint32_t value;
};

/* Each channel has one sender, which counts up. */
ZBUS_CHAN_DEFINE(urgent, struct count, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));
ZBUS_CHAN_DEFINE(relaxed, struct count, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));
ZBUS_CHAN_DEFINE(interrupt, struct count, NULL, NULL, ZBUS_OBSERVERS_EMPTY, ZBUS_MSG_INIT(0));

static const struct zbus_channel *const channels[] = {&urgent, &relaxed, &interrupt};

/* The last value that zbus has accepted from each sender */
static uint32_t sent[ARRAY_SIZE(channels)];

/*
 * Pages
 */

struct page_state {
	uint32_t magic;
	uint32_t seen[ARRAY_SIZE(channels)];
};

/* Two of these do not fit into the page pool. */
struct large_state {
	struct page_state common;
	char data[160];
};

/* Only used on the UI thread, or while it has nothing to do */
static uint32_t visible_seen[ARRAY_SIZE(channels)];
static int updates;
static int busy;
static int failures;
static bool fail_next;

REINS_TEXT_DEFINE(yard_title, "Yard");

static int page_open(struct reins_page_context *ctx)
{
	struct page_state *state = ctx->state;

	zassert_equal(state->magic, 0);
	k_busy_wait(100);
	if (fail_next) {
		fail_next = false;
		failures++;
		return -EIO;
	}
	state->magic = MAGIC;

	return 0;
}

static int page_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct page_state *state = ctx->state;
	struct count count;
	int ret;

	zassert_equal(state->magic, MAGIC, "update of a page that is not open");
	updates++;

	ARRAY_FOR_EACH(channels, i) {
		if (channels[i] != channel) {
			continue;
		}
		ret = zbus_chan_read(channel, &count, K_NO_WAIT);
		/* A sender can change the value right now. */
		k_busy_wait(30);
		if (ret != 0) {
			busy++;
			return ret;
		}
		zassert_true(count.value >= state->seen[i], "an old value");
		state->seen[i] = count.value;
		visible_seen[i] = count.value;
	}

	return 0;
}

static void page_close(struct reins_page_context *ctx)
{
	struct page_state *state = ctx->state;

	zassert_equal(state->magic, MAGIC);
	state->magic = 0;
	k_busy_wait(100);
}

#define TEST_PAGE(_name, _state)                                                                   \
	REINS_PAGE_DEFINE(yard, _name, &yard_title, _state, .open = page_open,                     \
			  .update = page_update, .close = page_close);                             \
	REINS_PAGE_WATCH(yard, _name, urgent);                                                     \
	REINS_PAGE_WATCH(yard, _name, relaxed);                                                    \
	REINS_PAGE_WATCH(yard, _name, interrupt)

REINS_APP_DEFINE(yard, &yard_title, "gate", struct reins_no_state);
TEST_PAGE(gate, struct page_state);
TEST_PAGE(barn, struct page_state);
TEST_PAGE(meadow, struct large_state);
TEST_PAGE(forest, struct large_state);

/*
 * Senders
 */

static atomic_t sending;
static K_SEM_DEFINE(start_urgent, 0, 1);
static K_SEM_DEFINE(start_relaxed, 0, 1);
static K_SEM_DEFINE(stopped, 0, 2);

/* Comes after the listener of the page, and keeps the channel locked for a while. */
static void slow_listener(const struct zbus_channel *channel)
{
	ARG_UNUSED(channel);

	k_busy_wait(20);
}

ZBUS_LISTENER_DEFINE(slow, slow_listener);
ZBUS_CHAN_ADD_OBS(urgent, slow, 9);
ZBUS_CHAN_ADD_OBS(relaxed, slow, 9);
ZBUS_CHAN_ADD_OBS(interrupt, slow, 9);

static void publish(size_t index, k_timeout_t timeout)
{
	const struct count count = {.value = sent[index] + 1};

	/* It is busy if the UI thread was interrupted while it was reading. */
	if (zbus_chan_pub(channels[index], &count, timeout) == 0) {
		sent[index] = count.value;
	}
}

static void urgent_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		k_sem_take(&start_urgent, K_FOREVER);
		while (atomic_get(&sending) != 0) {
			publish(0, K_MSEC(20));
			/* Without a pause, nobody else would run. */
			k_sleep(K_TICKS(1));
		}
		k_sem_give(&stopped);
	}
}

static void relaxed_thread(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		k_sem_take(&start_relaxed, K_FOREVER);
		while (atomic_get(&sending) != 0) {
			publish(1, K_FOREVER);
			k_busy_wait(7);
		}
		k_sem_give(&stopped);
	}
}

K_THREAD_DEFINE(urgent_id, 1024, urgent_thread, NULL, NULL, NULL, URGENT_PRIORITY, 0, 0);
K_THREAD_DEFINE(relaxed_id, 1024, relaxed_thread, NULL, NULL, NULL, RELAXED_PRIORITY, 0, 0);

static void timer_expired(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	publish(2, K_NO_WAIT);
}

static K_TIMER_DEFINE(timer, timer_expired, NULL);

/**
 * @brief Verify that no update is lost or comes too late while several senders are busy.
 *
 * @details
 * The variants of this test differ in the priority of the UI thread, and one of them uses the
 * address sanitizer. It stops the test if anybody touches the state of a closed page.
 *
 * Arrange:
 * - Four pages watch three channels. Each channel has its own sender: a thread that is more
 *   important than the UI thread, one that is less important, and an interrupt.
 *
 * Act:
 * - Change between the pages while all of them send. Some pages do not fit into the page pool
 *   together, some fail to open, and some open on top of themselves.
 * - Stop the senders at any time, and repeat all of this many times.
 *
 * Assert:
 * - Update only comes between open and close, and a value is never older than the one before.
 * - Shortly after the senders have stopped, the visible page has the last value of each.
 * - Values were published, and the page has also found a busy channel.
 *
 * @ingroup bridle_reins_updates_tests
 */
ZTEST(reins_updates_stress, test_stress)
{
	static const char *const pages[] = {"yard/barn", "yard/meadow", "yard/forest", "yard/barn",
					    "yard/gate"};
	int changes = 0;

	for (int round = 0; round < ROUNDS; round++) {
		atomic_set(&sending, 1);
		k_sem_give(&start_urgent);
		k_sem_give(&start_relaxed);
		k_timer_start(&timer, K_TICKS(1), K_TICKS(1));

		for (int i = 0; i < CHANGES; i++, changes++) {
			fail_next = changes % 7 == 3;
			zassert_ok(reins_replace(pages[changes % ARRAY_SIZE(pages)], &changes,
						 sizeof(changes)));
			if (changes % 3 == 0) {
				/* While this waits, the work queue refuses the work of others. */
				reins_dummy_sync();
			}
			k_sleep(K_TICKS(changes % 4));
			k_busy_wait((changes * 37) % 200);
		}

		/* At any point in time, also in the middle of a page change */
		zassert_ok(reins_open("yard/barn", &changes, sizeof(changes)));
		k_sleep(K_TICKS(round % 3));
		atomic_set(&sending, 0);
		k_timer_stop(&timer);
		zassert_ok(k_sem_take(&stopped, K_SECONDS(5)));
		zassert_ok(k_sem_take(&stopped, K_SECONDS(5)));

		k_sleep(SETTLE_TIME);
		ARRAY_FOR_EACH(channels, i) {
			zassert_equal(visible_seen[i], sent[i], "round %d, channel %d: %u, not %u",
				      round, (int)i, visible_seen[i], sent[i]);
		}
		/* The trace of the test backend would become too long. */
		trace_clear();
	}

	TC_PRINT("%u, %u and %u values sent, %d updates, %d of them busy, %d failures\n", sent[0],
		 sent[1], sent[2], updates, busy, failures);
	ARRAY_FOR_EACH(channels, i) {
		zassert_true(sent[i] > ROUNDS);
	}
	zassert_true(updates > ROUNDS);
	zassert_true(busy > 0);
	zassert_true(failures > 0);
}

ZTEST_SUITE(reins_updates_stress, NULL, NULL, NULL, NULL, NULL);
