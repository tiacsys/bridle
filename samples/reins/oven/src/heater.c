/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The service that does the actual work. It does not know that there is a
 * display. The heater is only simulated, do not use this for a real one.
 *
 * The state machine and the temperature are only used in the system work queue, so they
 * need no lock. Other threads only leave a request.
 */

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/smf.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <zephyr/zbus/zbus.h>

#include "heater.h"

LOG_MODULE_REGISTER(heater_service);

#define STEP_PERIOD    K_MSEC(200)
#define STEP_DEGREES   2
#define DEFAULT_TARGET 180

/* Copying a message takes much less than this. */
#define PUBLISH_TIMEOUT K_MSEC(50)

ZBUS_CHAN_DEFINE(heater_channel, struct heater_status, NULL, NULL, ZBUS_OBSERVERS_EMPTY,
		 ZBUS_MSG_INIT(.temperature = HEATER_ROOM, .target = DEFAULT_TARGET,
			       .state = HEATER_OFF));

/* What others want */
static atomic_t wanted_target = ATOMIC_INIT(DEFAULT_TARGET);
static atomic_t wanted_on = ATOMIC_INIT(true);

static struct {
	/* SMF needs this as the first member. */
	struct smf_ctx ctx;
	enum heater_state state;
	int temperature;
	int target;
} heater = {.temperature = HEATER_ROOM, .target = DEFAULT_TARGET};

/*
 * State machine
 */

static enum smf_state_result off_run(void *obj)
{
	ARG_UNUSED(obj);

	heater.temperature = MAX(heater.temperature - STEP_DEGREES, HEATER_ROOM);

	return SMF_EVENT_HANDLED;
}

static enum smf_state_result heating_run(void *obj)
{
	ARG_UNUSED(obj);

	heater.temperature = MIN(heater.temperature + STEP_DEGREES, heater.target);

	return SMF_EVENT_HANDLED;
}

static enum smf_state_result cooling_run(void *obj)
{
	ARG_UNUSED(obj);

	heater.temperature = MAX(heater.temperature - STEP_DEGREES, heater.target);

	return SMF_EVENT_HANDLED;
}

static void off_entry(void *obj)
{
	ARG_UNUSED(obj);

	LOG_INF("Off");
}

static void heating_entry(void *obj)
{
	ARG_UNUSED(obj);

	LOG_INF("Heating");
}

static void holding_entry(void *obj)
{
	ARG_UNUSED(obj);

	LOG_INF("Target reached, %d °C", heater.temperature);
}

static void cooling_entry(void *obj)
{
	ARG_UNUSED(obj);

	LOG_INF("Cooling down");
}

static const struct smf_state states[] = {
	[HEATER_OFF] = SMF_CREATE_STATE(off_entry, off_run, NULL, NULL, NULL),
	[HEATER_HEATING] = SMF_CREATE_STATE(heating_entry, heating_run, NULL, NULL, NULL),
	[HEATER_HOLDING] = SMF_CREATE_STATE(holding_entry, NULL, NULL, NULL, NULL),
	[HEATER_COOLING] = SMF_CREATE_STATE(cooling_entry, cooling_run, NULL, NULL, NULL),
};

/* The state that fits to the temperature and to the target */
static enum heater_state next_state(void)
{
	if (!atomic_get(&wanted_on)) {
		return HEATER_OFF;
	}
	if (heater.temperature < heater.target) {
		return HEATER_HEATING;
	}

	return heater.temperature > heater.target ? HEATER_COOLING : HEATER_HOLDING;
}

/*
 * All transitions follow the same rule, so they are in one place. This is also the only place
 * that takes over a new target. The state and the target always fit together, even if a
 * request arrives in the middle of a step.
 */
static void change_state(void)
{
	enum heater_state next;

	heater.target = heater_target();
	next = next_state();
	if (next != heater.state) {
		heater.state = next;
		smf_set_state(SMF_CTX(&heater), &states[next]);
	}
}

static void publish(void)
{
	const struct heater_status status = {
		.time = k_uptime_get(),
		.temperature = heater.temperature,
		.target = heater.target,
		.state = heater.state,
	};
	int ret = zbus_chan_pub(&heater_channel, &status, PUBLISH_TIMEOUT);

	if (ret != 0) {
		/* The next step publishes again. */
		LOG_WRN("Status not published (%d)", ret);
	}
}

static void step_handler(struct k_work *work)
{
	k_work_schedule(k_work_delayable_from_work(work), STEP_PERIOD);
	(void)smf_run_state(SMF_CTX(&heater));
	change_state();
	publish();
}

static K_WORK_DELAYABLE_DEFINE(step_work, step_handler);

/* Do not wait for the next step, so that the user sees at once what a button does. */
static void request_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	if (SMF_CTX(&heater)->current == NULL) {
		/* Somebody was faster than heater_init(), which asks again. */
		return;
	}

	change_state();
	publish();
}

static K_WORK_DEFINE(request_work, request_handler);

/*
 * For other threads
 */

int heater_target(void)
{
	return atomic_get(&wanted_target);
}

void heater_set_target(int target)
{
	int limited = CLAMP(target, HEATER_TARGET_MIN, HEATER_TARGET_MAX);

	atomic_set(&wanted_target, limited);
	LOG_INF("Target %d °C%s", limited, limited != target ? " (limit)" : "");
	k_work_submit(&request_work);
}

void heater_switch(bool on)
{
	atomic_set(&wanted_on, on);
	k_work_submit(&request_work);
}

static int heater_init(void)
{
	heater.state = next_state();
	smf_set_initial(SMF_CTX(&heater), &states[heater.state]);
	k_work_submit(&request_work);
	k_work_schedule(&step_work, STEP_PERIOD);

	return 0;
}

SYS_INIT(heater_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
