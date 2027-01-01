/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include "service/heater.h"

/* All states that the heater had, without repetitions */
static enum heater_state history[32];
static size_t count;

static void record(const struct zbus_channel *channel)
{
	const struct heater_status *status = zbus_chan_const_msg(channel);

	if (count < ARRAY_SIZE(history) && (count == 0 || history[count - 1] != status->state)) {
		history[count++] = status->state;
	}
}

ZBUS_LISTENER_DEFINE(recorder, record);
ZBUS_CHAN_ADD_OBS(heater_channel, recorder, 0);

/**
 * @brief The program shows all states of the heater, and starts again at its end
 *
 * @ingroup bridle_reins_heater_tests
 */
ZTEST(reins_heater_program, test_loop)
{
	static const enum heater_state round[] = {
		HEATER_HEATING, HEATER_HOLDING, HEATER_COOLING, HEATER_HOLDING, HEATER_OFF,
	};

	/* Three rounds take a bit more than three minutes. */
	k_sleep(K_SECONDS(200));
	zassert_true(count >= 3 * ARRAY_SIZE(round), "Only %zu states", count);
	for (size_t i = 0; i < 3 * ARRAY_SIZE(round); i++) {
		zassert_equal(history[i], round[i % ARRAY_SIZE(round)], "State %zu is %d", i,
			      history[i]);
	}
}

ZTEST_SUITE(reins_heater_program, NULL, NULL, NULL, NULL, NULL);
