/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdlib.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include "service/heater.h"

/**
 * @defgroup bridle_reins_heater_tests Reins Heater Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* The heater changes by 2 °C at a time, five times per second. */
#define LARGEST_STEP 2
/* Target of a request that comes before the heater has started */
#define EARLY_TARGET 170
/* From the room temperature to the maximum takes 23 seconds. */
#define LONG_ENOUGH  30

/* The very first message */
static struct heater_status first;
static bool has_first;
/* What the heater has published since the start of the test */
static struct heater_status latest;
static int messages;
static int largest_step;

/* Runs in the thread of the heater, which cannot be interrupted by a test. */
static void record(const struct zbus_channel *channel)
{
	const struct heater_status *status = zbus_chan_const_msg(channel);

	if (!has_first) {
		has_first = true;
		first = *status;
	}
	if (messages > 0) {
		largest_step = MAX(largest_step, abs(status->temperature - latest.temperature));
	}
	latest = *status;
	messages++;
}

ZBUS_LISTENER_DEFINE(recorder, record);
ZBUS_CHAN_ADD_OBS(heater_channel, recorder, 0);

static int early_request(void)
{
	heater_set_target(EARLY_TARGET);

	return 0;
}

SYS_INIT(early_request, POST_KERNEL, CONFIG_APPLICATION_INIT_PRIORITY);

static struct heater_status read_status(void)
{
	struct heater_status status;

	zassert_ok(zbus_chan_read(&heater_channel, &status, K_MSEC(100)));

	return status;
}

/* Wait until the oven has this temperature and state. */
static void wait_for(enum heater_state state, int temperature)
{
	struct heater_status status = read_status();

	for (int i = 0; i < 10 * LONG_ENOUGH; i++) {
		if (status.state == state && status.temperature == temperature) {
			return;
		}
		k_sleep(K_MSEC(100));
		status = read_status();
	}
	zassert_unreachable("The oven has %d degrees in state %d instead of %d in state %d",
			    status.temperature, status.state, temperature, state);
}

/* Each test starts with an oven that is cold and switched off. */
static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	heater_switch(false);
	heater_set_target(180);
	wait_for(HEATER_OFF, HEATER_ROOM);
	messages = 0;
	largest_step = 0;
}

/**
 * @brief The heater starts by itself, and begins to heat
 *
 * There is no code in this image that starts it.
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_starts_by_itself)
{
	zassert_equal(first.state, HEATER_HEATING);
	zassert_equal(first.temperature, HEATER_ROOM);
}

/**
 * @brief A request that comes before the heater has started is not lost
 *
 * Another part of the device can start earlier. This must not disturb the state machine.
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_early_request)
{
	zassert_equal(first.target, EARLY_TARGET);
	zassert_equal(first.state, HEATER_HEATING);
}

/**
 * @brief The state follows the temperature and the target, through all four states
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_states)
{
	heater_set_target(60);
	heater_switch(true);
	k_sleep(K_SECONDS(1));
	zassert_equal(read_status().state, HEATER_HEATING);
	wait_for(HEATER_HOLDING, 60);

	/* It really holds the temperature. */
	k_sleep(K_SECONDS(2));
	zassert_equal(read_status().state, HEATER_HOLDING);
	zassert_equal(read_status().temperature, 60);

	heater_set_target(50);
	k_sleep(K_MSEC(300));
	zassert_equal(read_status().state, HEATER_COOLING);
	wait_for(HEATER_HOLDING, 50);

	heater_switch(false);
	k_sleep(K_SECONDS(1));
	zassert_equal(read_status().state, HEATER_OFF);
	zassert_true(read_status().temperature < 50);
	wait_for(HEATER_OFF, HEATER_ROOM);
}

/**
 * @brief The temperature never jumps, also if the target changes in the middle of heating
 *
 * A new target that is lower than the temperature must lead to cooling, and not to an oven
 * that has the new temperature at once.
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_no_jumps)
{
	heater_switch(true);
	k_sleep(K_SECONDS(10));
	zassert_true(latest.temperature > 100);
	heater_set_target(70);
	wait_for(HEATER_HOLDING, 70);
	zassert_true(largest_step > 0 && largest_step <= LARGEST_STEP, "%d degrees", largest_step);
}

/**
 * @brief The heater publishes at least twice per second, also if nothing changes
 *
 * A page that shows a curve needs a value for each point in time.
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_publishes_all_the_time)
{
	int64_t start = latest.time;

	k_sleep(K_SECONDS(10));
	zassert_true(messages >= 20, "%d messages", messages);
	/* The time belongs to the message, so it goes on although the temperature is the same. */
	zassert_within(latest.time - start, 10 * MSEC_PER_SEC, MSEC_PER_SEC);
	zassert_equal(latest.temperature, HEATER_ROOM);
}

/**
 * @brief A request has an effect at once, and does not wait for the next step
 *
 * Otherwise the user would press a button and see nothing for a moment.
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_requests_at_once)
{
	for (int target = 100; target < 110; target++) {
		heater_set_target(target);
		zassert_equal(read_status().target, target);
	}

	heater_switch(true);
	zassert_equal(read_status().state, HEATER_HEATING);
	heater_switch(false);
	zassert_equal(read_status().state, HEATER_OFF);
}

/**
 * @brief A target outside of the range becomes the nearest possible one
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_limits)
{
	heater_set_target(HEATER_TARGET_MAX + 1);
	zassert_equal(heater_target(), HEATER_TARGET_MAX);
	zassert_equal(read_status().target, HEATER_TARGET_MAX);

	heater_set_target(-10);
	zassert_equal(heater_target(), HEATER_TARGET_MIN);
}

/**
 * @brief The oven goes on although somebody keeps the channel locked
 *
 * Nobody should do that, but the work of the device must not depend on it.
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater, test_busy_channel)
{
	heater_switch(true);
	zassert_ok(zbus_chan_claim(&heater_channel, K_MSEC(100)));
	k_sleep(K_SECONDS(2));
	zassert_ok(zbus_chan_finish(&heater_channel));

	k_sleep(K_MSEC(300));
	/* About 11 steps in 2.3 seconds */
	zassert_true(read_status().temperature >= HEATER_ROOM + 9 * LARGEST_STEP, "%d degrees",
		     read_status().temperature);
}

ZTEST_SUITE(reins_heater, NULL, NULL, before, NULL, NULL);
