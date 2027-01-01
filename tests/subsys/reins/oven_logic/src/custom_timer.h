/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* What the tests see of the page in custom_timer.c */

#ifndef CUSTOM_TIMER_H_
#define CUSTOM_TIMER_H_

#include <bridle/reins/text.h>

#include "pages/timer_presenter.h"

struct timer_view {
	int minutes;
	const struct reins_text *button;
};

/** What the page shows */
extern struct timer_view custom_timer_view;

/** What the action next sets, as if the cook moved a slider */
extern int custom_timer_wanted;

#endif /* CUSTOM_TIMER_H_ */
