/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SAMPLE_LED_H_
#define SAMPLE_LED_H_

#include <stdbool.h>
#include <stdint.h>

/* The service of the LED with the devicetree alias led0 */

#define LED_BLINKS_MAX    100
#define LED_PERIOD_MIN_MS 20
#define LED_PERIOD_MAX_MS 10000

/* Call the functions from threads, not from interrupts. No function waits for the blinking. */

/* Switch the LED on or off. This ends a blinking. Returns 0 or a negative error code. */
int led_set(bool on);

/*
 * Start to blink: count times on and off, each time one period. A new call replaces
 * a running blinking. Returns -EINVAL if a value is out of range, or the error of the
 * GPIO driver.
 */
int led_blink(uint32_t count, uint32_t period_ms);

/* The state of the service */
struct led_state {
	bool on;
	/* False from the return of led_blink() to the end of its last period */
	bool finished;
	/* The error of the last switch of the pin, 0 if it worked */
	int error;
};

/*
 * Get the state in one step, so that its parts fit together.
 *
 * A fault of the GPIO driver ends a blinking. The error stays until the next command.
 * A command of another caller, for example of the shell, also ends a blinking and
 * clears the error. A caller that waits for its own blinking then sees it as
 * finished. If your service must tell these cases apart, give each command a number.
 */
void led_get_state(struct led_state *state);

/*
 * Set the function that the service calls after each change of the state. The call
 * comes from a thread that changes the state.
 */
void led_set_listener(void (*listener)(void));

#endif /* SAMPLE_LED_H_ */
