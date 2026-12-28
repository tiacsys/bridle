/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The clock in the status bar. Like any other item, it only uses the public API.
 *
 * It asks for a refresh when the minute changes. Zephyr does not tell when somebody sets
 * the system time, so the product has to ask for a refresh then.
 */

#include <stdint.h>
#include <time.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/clock.h>
#include <zephyr/sys/printk.h>

#include <bridle/reins/status_bar.h>

/*
 * 2000-01-01. The system time starts with 1970 when the device starts, so an earlier
 * time means that nobody has set it.
 */
#define FIRST_VALID_TIME 946684800

static void minute_changed(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	reins_status_bar_refresh();
}

static K_TIMER_DEFINE(next_minute, minute_changed, NULL);

/* The timer runs only once each time. So it stops by itself while the bar is hidden. */
static const char *clock_text(void)
{
	/* Always 6 bytes, but the compiler cannot know this. */
	static char text[24];
	struct timespec now = {0};
	uint32_t minute;
	uint32_t elapsed;

	(void)sys_clock_gettime(SYS_CLOCK_REALTIME, &now);
	if (now.tv_sec < FIRST_VALID_TIME) {
		k_timer_stop(&next_minute);
		return "--:--";
	}

	/* Zephyr rounds a timeout up, so the timer never expires before the minute changes. */
	elapsed = (uint32_t)(now.tv_sec % 60) * MSEC_PER_SEC + now.tv_nsec / NSEC_PER_MSEC;
	k_timer_start(&next_minute, K_MSEC(60 * MSEC_PER_SEC - elapsed), K_NO_WAIT);

	minute = (uint32_t)(now.tv_sec / 60 % (24 * 60));
	snprintk(text, sizeof(text), "%02u:%02u", minute / 60, minute % 60);

	return text;
}

REINS_STATUS_ITEM_DEFINE(clock, CONFIG_REINS_STATUS_CLOCK_PRIORITY, clock_text);
