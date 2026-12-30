/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A fan. It does not know who controls it. */

#ifndef FAN_H_
#define FAN_H_

#include <stdint.h>

/* The fan does not start with less. */
#define FAN_MIN_PERCENT 20
#define FAN_MAX_PERCENT 100

/* Start the fan or change its speed. Return -ERANGE if the speed is not possible. */
int fan_set(uint32_t percent);

void fan_stop(void);

/* Return the speed in percent, or 0 if the fan is off. */
uint32_t fan_get(void);

#endif /* FAN_H_ */
