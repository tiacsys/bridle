/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef HEATER_H_
#define HEATER_H_

/** Lowest and highest target temperature in °C */
#define HEATER_TARGET_MIN 50
#define HEATER_TARGET_MAX 250

/** @brief Get the current temperature in °C, from any thread */
int heater_temperature(void);

/** @brief Get the target temperature in °C, from any thread */
int heater_target(void);

/** @brief Set the target temperature, limited to the range above */
void heater_set_target(int target);

#endif /* HEATER_H_ */
