/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_dummy_tests Reins Dummy Backend Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* A small app, tested in the same way as a product would do it. */

struct lamp_state {
	bool on;
};

REINS_TEXT_DEFINE(lamp_title, "Lamp");

static int lamp_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

static bool lamp_main_action(struct reins_page_context *ctx, reins_action_t action)
{
	struct lamp_state *lamp = ctx->app_state;

	switch (action) {
	case REINS_ACTION_SELECT:
		lamp->on = !lamp->on;
		return true;
	case REINS_ACTION_NEXT:
		return reins_open("lamp/colour", NULL, 0) == 0;
	default:
		return false;
	}
}

REINS_APP_DEFINE(lamp, &lamp_title, "main", struct lamp_state);
REINS_PAGE_DEFINE(lamp, main, &lamp_title, struct reins_no_state, .open = lamp_open,
		  .action = lamp_main_action);
REINS_PAGE_DEFINE(lamp, colour, &lamp_title, struct reins_no_state, .open = lamp_open);

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	reins_home();
	reins_dummy_sync();
}

/**
 * @brief Actions reach the page, and the page changes before the call returns
 *
 * @ingroup bridle_reins_dummy_tests
 */
ZTEST(reins_dummy, test_action)
{
	const struct lamp_state *lamp = reins_page_find("lamp")->app->state;

	zassert_equal_ptr(reins_dummy_visible(), reins_page_find("lamp/main"));

	zassert_true(reins_dummy_action(REINS_ACTION_SELECT));
	zassert_true(lamp->on);
	zassert_false(reins_dummy_action(REINS_ACTION_PREVIOUS));

	zassert_true(reins_dummy_action(REINS_ACTION_NEXT));
	zassert_equal_ptr(reins_dummy_visible(), reins_page_find("lamp/colour"));
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	zassert_equal_ptr(reins_dummy_visible(), reins_page_find("lamp/main"));
}

/**
 * @brief The focus belongs to the visible page
 *
 * @ingroup bridle_reins_dummy_tests
 */
ZTEST(reins_dummy, test_focus)
{
	reins_dummy_focus_set(4);
	zassert_ok(reins_open("lamp/colour", NULL, 0));
	reins_dummy_sync();
	zassert_equal(reins_dummy_focus_get(), 0);

	zassert_ok(reins_back());
	reins_dummy_sync();
	zassert_equal(reins_dummy_focus_get(), 4);
}

ZTEST_SUITE(reins_dummy, NULL, NULL, before, NULL, NULL);
