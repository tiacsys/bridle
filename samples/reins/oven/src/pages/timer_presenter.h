/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The presenter of the timer page decides what the page shows, and what happens when the cook
 * uses it. It does not know LVGL and not which widgets the page has. So a page that looks
 * different can use it, and a test can put another view in its place.
 */

#ifndef TIMER_PRESENTER_H_
#define TIMER_PRESENTER_H_

#include <stdbool.h>

#include <bridle/reins/page.h>
#include <bridle/reins/text.h>

#include "oven_app.h"
#include "service/baking.h"

/** What the presenter needs from a view. The view, or a test, defines these. */
struct timer_view;

/** @brief Show the baking time that is set, also in the widget that changes it */
void timer_view_show_minutes(struct timer_view *view, int minutes);

/** @brief Show what the button does that starts or stops, in the current language */
void timer_view_show_button(struct timer_view *view, const struct reins_text *text);

/** @brief State of the presenter, a part of the page state */
struct timer_presenter {
	struct timer_view *view;
	/** The page that asks */
	const struct reins_page_context *ctx;
	struct oven *oven;
	bool baking;
	/** The id of the question whether to stop, or 0 */
	int question;
	/** Baking time when the page was opened */
	int old_minutes;
};

/** @brief Start when the page opens. The view is complete and gets its first values. */
void timer_presenter_init(struct timer_presenter *presenter, struct timer_view *view,
			  const struct reins_page_context *ctx);

/** @brief Show a new status of the baking time */
void timer_presenter_update(struct timer_presenter *presenter, const struct baking_status *status);

/** @brief The cook wants another baking time */
void timer_presenter_set_minutes(struct timer_presenter *presenter, int minutes);

/** @brief The cook wants a shorter baking time, one step less */
void timer_presenter_shorter(struct timer_presenter *presenter);

/** @brief The cook wants a longer baking time, one step more */
void timer_presenter_longer(struct timer_presenter *presenter);

/** @brief The cook has pressed the button that starts or stops */
void timer_presenter_start_or_stop(struct timer_presenter *presenter);

/** @brief The cook has pressed the button that leads back */
void timer_presenter_back(struct timer_presenter *presenter);

/** @brief The page closes */
void timer_presenter_close(struct timer_presenter *presenter);

#endif /* TIMER_PRESENTER_H_ */
