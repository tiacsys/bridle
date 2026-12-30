/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief A number for each start of the device
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_BOOT_NUMBER_H_
#define BRIDLE_INCLUDE_BRIDLE_BOOT_NUMBER_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Tell the starts of a device apart
 * @defgroup boot_number Number of the start
 * @ingroup services
 * @since 4.6
 * @version 0.1.0
 *
 * Many numbers begin again after a reset, for example those of script runs. Together with the
 * number of the start, they are unique.
 *
 * The number is random and has 48 bits. Thus each program can read it without a loss, also if it
 * keeps numbers as double. After one million starts, two of them have the same number with a
 * probability of 0.2 %.
 *
 * @warning The number needs an entropy driver for the device tree property @c zephyr,entropy.
 * Without one, for example in QEMU for an Arm Cortex-M3, it is @b not unique: most or all starts
 *          have the same number. The same is true if the driver does not work at the start. For
 *          example, on the nRF5340 it needs Bluetooth, which starts later. The log then shows a
 *          warning. On native_sim, the number comes from the PC, so it is different at each start,
 *          also with the same @c \--seed.
 * @{
 */

/**
 * @brief Get the number of this start
 *
 * The number exists before the initialization level APPLICATION.
 *
 * @isr_ok
 *
 * @return The number, from 1 to 2^48 - 1. It stays the same until the next reset.
 */
uint64_t boot_number_get(void);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_BOOT_NUMBER_H_ */
