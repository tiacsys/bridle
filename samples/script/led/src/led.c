/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The LED service. It does not know the shell or the scripts. */

#include <errno.h>

#include <zephyr/drivers/gpio.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include "led.h"

static const struct gpio_dt_spec pin = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

static void blink_step(struct k_work *work);

/* A mutex and not a spinlock: some LEDs are on a port expander, for example on I2C. */
static K_MUTEX_DEFINE(lock);
static K_WORK_DELAYABLE_DEFINE(blink_work, blink_step);
static void (*changed)(void);
static bool lit;
/* Half periods until the end of the blinking, 0 if the LED does not blink */
static uint32_t half_periods;
static k_timeout_t half_period;
/* The result of the last switch of the pin */
static int fault;

static int switch_pin(bool on)
{
	int ret = gpio_pin_set_dt(&pin, on);

	if (ret == 0) {
		lit = on;
	}
	fault = ret;

	return ret;
}

/* Call without the lock, so that the listener can use the service */
static void notify(void)
{
	if (changed != NULL) {
		changed();
	}
}

static void blink_step(struct k_work *work)
{
	ARG_UNUSED(work);

	k_mutex_lock(&lock, K_FOREVER);

	/*
	 * A command can come while this function waits for the lock. Then the blinking
	 * ended, or a new one has its own step in the queue.
	 */
	if (half_periods == 0 ||
	    (k_work_delayable_busy_get(&blink_work) & (K_WORK_DELAYED | K_WORK_QUEUED)) != 0) {
		k_mutex_unlock(&lock);
		return;
	}

	half_periods--;
	if (half_periods > 0) {
		/* The LED is on in the first half of each period. */
		if (switch_pin(half_periods % 2 == 0) != 0) {
			half_periods = 0;
		} else {
			k_work_schedule(&blink_work, half_period);
		}
	}

	k_mutex_unlock(&lock);
	notify();
}

int led_set(bool on)
{
	int ret;

	k_mutex_lock(&lock, K_FOREVER);
	/* A step that is still in the queue finds 0 and does nothing. */
	half_periods = 0;
	ret = switch_pin(on);
	k_mutex_unlock(&lock);
	notify();

	return ret;
}

int led_blink(uint32_t count, uint32_t period_ms)
{
	int ret;

	if (count < 1 || count > LED_BLINKS_MAX || period_ms < LED_PERIOD_MIN_MS ||
	    period_ms > LED_PERIOD_MAX_MS) {
		return -EINVAL;
	}

	k_mutex_lock(&lock, K_FOREVER);
	/* The new state is complete before the function returns. */
	ret = switch_pin(true);
	half_periods = (ret == 0) ? 2 * count : 0;
	if (ret == 0) {
		half_period = K_MSEC(period_ms / 2);
		k_work_reschedule(&blink_work, half_period);
	}
	k_mutex_unlock(&lock);
	notify();

	return ret;
}

void led_get_state(struct led_state *state)
{
	k_mutex_lock(&lock, K_FOREVER);
	state->on = lit;
	state->finished = half_periods == 0;
	state->error = fault;
	k_mutex_unlock(&lock);
}

void led_set_listener(void (*listener)(void))
{
	changed = listener;
}

static int led_init(void)
{
	if (!gpio_is_ready_dt(&pin)) {
		return -ENODEV;
	}

	return gpio_pin_configure_dt(&pin, GPIO_OUTPUT_INACTIVE);
}

SYS_INIT(led_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
