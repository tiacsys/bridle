/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TOUR_HEATER_H_
#define TOUR_HEATER_H_

/* A service of the application, here without real hardware */

#define HEATER_POWER_MAX 100

/* Set the power in percent. Returns -EINVAL if the value is out of range. */
int heater_set(int power);

int heater_get(void);

#endif /* TOUR_HEATER_H_ */
