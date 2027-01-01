/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef GARAGE_GARAGE_H_
#define GARAGE_GARAGE_H_

#include <bridle/reins/reins.h>

/** Lamps that are on after a restart */
#define GARAGE_LAMPS_AT_START 2

/** What all pages of the app share */
struct garage {
	/** Number of lamps that are on */
	int lamps;
};

REINS_APP_DECLARE(garage, struct garage);

#endif /* GARAGE_GARAGE_H_ */
