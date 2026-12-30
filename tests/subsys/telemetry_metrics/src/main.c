/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The groups "kernel" and "script", read as a reader of the telemetry. */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/ztest.h>

#include <bridle/script/script.h>
#include <bridle/telemetry/telemetry.h>

#include <telemetry_decode.h>

#define HAS_HEAP (K_HEAP_MEM_POOL_SIZE > 0)

/* Channels of the group "kernel" */
#define CPU             0
#define HEAP_USED       1
#define HEAP_PEAK       2
#define KERNEL_CHANNELS (HAS_HEAP ? 3 : 1)

/* Channels of the group "script" */
#define SCRIPT_USED 0
#define SCRIPT_PEAK 1

/* At most this number of samples in one call of collect() */
#define SAMPLES 64

static struct telemetry_reader reader;
static struct message_r message;
static uint8_t buffer[CONFIG_TELEMETRY_MESSAGE_SIZE];

struct samples {
	int32_t values[SAMPLES][3];
	size_t count;
};

static struct samples kernel;
static struct samples script;

static uint32_t kernel_group;
static uint32_t script_group;

static bool same(const struct zcbor_string *string, const char *text)
{
	return string->len == strlen(text) && memcmp(string->value, text, string->len) == 0;
}

static int read_message(k_timeout_t timeout)
{
	int size = telemetry_read(&reader, buffer, sizeof(buffer), timeout);

	if (size > 0) {
		zassert_ok(cbor_decode_message(buffer, size, &message, NULL));
	}

	return size;
}

/* Open the reader, and find the two groups in the hello message. */
static void open_reader(void)
{
	const struct hello *hello = &message.message_hello_m;

	zassert_ok(telemetry_open(&reader));
	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_hello_m_c);
	kernel_group = UINT32_MAX;
	script_group = UINT32_MAX;
	for (size_t i = 0; i < hello->map_groups_group_info_m_count; i++) {
		const struct group_info *group = &hello->map_groups_group_info_m[i];

		if (same(&group->group_info_name, "kernel")) {
			kernel_group = i;
		} else if (same(&group->group_info_name, "script")) {
			script_group = i;
		}
	}
	zassert_not_equal(kernel_group, UINT32_MAX);
	zassert_not_equal(script_group, UINT32_MAX);
}

/* Read the samples for this time. */
static void collect(int32_t ms)
{
	const struct block *block = &message.message_block_m;
	int64_t end = k_uptime_get() + ms;

	kernel.count = 0;
	script.count = 0;
	while (k_uptime_get() < end) {
		struct samples *samples;
		size_t channels;

		if (read_message(K_MSEC(end - k_uptime_get())) <= 0 ||
		    message.message_choice != message_block_m_c) {
			continue;
		}
		if (block->block_group == kernel_group) {
			samples = &kernel;
			channels = KERNEL_CHANNELS;
		} else {
			zassert_equal(block->block_group, script_group);
			samples = &script;
			channels = 2;
		}
		for (size_t i = 0; i < block->block_data.len / sizeof(int32_t); i++) {
			zassert_true(samples->count < SAMPLES);
			samples->values[samples->count][i % channels] =
				sys_get_le32(&block->block_data.value[i * sizeof(int32_t)]);
			samples->count += i % channels == channels - 1;
		}
	}
}

static int32_t highest(const struct samples *samples, int channel)
{
	int32_t value = 0;

	for (size_t i = 0; i < samples->count; i++) {
		value = MAX(value, samples->values[i][channel]);
	}

	return value;
}

static int32_t latest(const struct samples *samples, int channel)
{
	zassert_true(samples->count > 0);

	return samples->values[samples->count - 1][channel];
}

ZTEST(metrics, test_hello_lists_the_channels)
{
	const struct hello *hello = &message.message_hello_m;
	const struct group_info *group;

	open_reader();

	group = &hello->map_groups_group_info_m[kernel_group];
	zassert_equal(group->group_info_type_choice, group_info_type_i32_tstr_c);
	zassert_equal(group->group_info_period, 100000);
	zassert_equal(group->group_info_channels_channel_info_m_count, KERNEL_CHANNELS);
	zassert_true(same(&group->group_info_channels_channel_info_m[CPU].channel_info_name,
			  "cpu load"));
	zassert_true(same(&group->group_info_channels_channel_info_m[CPU].channel_info_unit, "%"));
	zassert_equal(group->group_info_channels_channel_info_m[CPU].channel_info_scale, 0.1f);
#if HAS_HEAP
	zassert_true(same(&group->group_info_channels_channel_info_m[HEAP_PEAK].channel_info_name,
			  "heap peak"));
#endif

	group = &hello->map_groups_group_info_m[script_group];
	zassert_equal(group->group_info_period, 50000);
	zassert_equal(group->group_info_channels_channel_info_m_count, 2);
	zassert_true(same(&group->group_info_channels_channel_info_m[0].channel_info_unit, "B"));
}

static atomic_t busy;
static K_SEM_DEFINE(start_busy, 0, 1);

/* A thread that uses the CPU while "busy" is set. The test thread interrupts it. */
static void use_cpu(void *p1, void *p2, void *p3)
{
	while (true) {
		(void)k_sem_take(&start_busy, K_FOREVER);
		while (atomic_get(&busy) != 0) {
			k_busy_wait(100);
		}
	}
}

K_THREAD_DEFINE(user, 1024, use_cpu, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);

static void set_busy(bool on)
{
	atomic_set(&busy, on);
	if (on) {
		k_sem_give(&start_busy);
	}
}

ZTEST(metrics, test_cpu_load)
{
	open_reader();
	collect(600);
	zassert_true(kernel.count >= 4);
	zassert_true(highest(&kernel, CPU) < 100, "idle: %d", highest(&kernel, CPU));

	set_busy(true);
	collect(600);
	set_busy(false);
	zassert_true(latest(&kernel, CPU) > 900, "busy: %d", latest(&kernel, CPU));
	zassert_true(latest(&kernel, CPU) <= 1000);
}

/* The first value of a reader does not include the time before it. */
ZTEST(metrics, test_cpu_load_starts_with_the_reader)
{
	open_reader();
	collect(300);
	telemetry_close(&reader);

	set_busy(true);
	k_msleep(1000);
	set_busy(false);

	open_reader();
	collect(500);
	zassert_true(kernel.count >= 3);
	zassert_true(highest(&kernel, CPU) < 100, "%d", highest(&kernel, CPU));
}

ZTEST(metrics, test_system_heap)
{
#if HAS_HEAP
	int32_t before;
	void *memory;

	open_reader();
	collect(300);
	before = latest(&kernel, HEAP_USED);

	memory = k_malloc(4096);
	zassert_not_null(memory);
	collect(300);
	zassert_between_inclusive(latest(&kernel, HEAP_USED), before + 4096, before + 4200);

	k_free(memory);
	collect(300);
	zassert_equal(latest(&kernel, HEAP_USED), before);
	zassert_true(latest(&kernel, HEAP_PEAK) >= before + 4096);
#else
	ztest_test_skip();
#endif
}

static K_SEM_DEFINE(ended_sem, 0, 1);
static struct script_report report;

static void ended(const struct script_report *r)
{
	report = *r;
	k_sem_give(&ended_sem);
}

SCRIPT_LISTENER_DEFINE(test_listener, NULL, ended);

ZTEST(metrics, test_script_heap)
{
	static const char text[] = "sleep(0.3) "
				   "local data = string.rep('x', 4000) "
				   "sleep(0.3) "
				   "data = nil collectgarbage() "
				   "sleep(0.3)";
	static struct script test = {.name = "test", .text = text, .size = sizeof(text) - 1};
	int32_t first;
	int32_t top;

	open_reader();
	zassert_ok(script_start(&test));
	collect(250);
	first = latest(&script, SCRIPT_USED);
	zassert_true(first > 0);
	collect(300);
	top = latest(&script, SCRIPT_USED);
	zassert_true(top >= first + 4000, "%d, then %d", first, top);
	collect(300);
	zassert_true(latest(&script, SCRIPT_USED) <= top - 3500);
	zassert_true(latest(&script, SCRIPT_PEAK) >= top);
	zassert_ok(k_sem_take(&ended_sem, K_SECONDS(10)));
	zassert_equal(report.result, SCRIPT_DONE, "%s", report.message);
}

static void clean(void *fixture)
{
	ARG_UNUSED(fixture);

	set_busy(false);
	telemetry_close(&reader);
}

ZTEST_SUITE(metrics, NULL, NULL, NULL, clean, NULL);
