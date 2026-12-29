/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TOUR_PUMP_H_
#define TOUR_PUMP_H_

#include <stdbool.h>

/* A service that needs time for its work, here without real hardware */

#define PUMP_VOLUME_MAX 100

/*
 * Start to move a volume in ml. The function does not wait. Returns -EINVAL if the
 * value is out of range, and -EBUSY if the pump moves.
 */
int pump_move(int volume);

/* The function returns after the end of the movement. */
void pump_stop(void);

/* False from the return of pump_move() to the end of the movement */
bool pump_finished(void);

/* Set the function that the pump calls after each end of a movement, also after pump_stop(). */
void pump_set_listener(void (*listener)(void));

#endif /* TOUR_PUMP_H_ */
