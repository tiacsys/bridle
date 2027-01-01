/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/ztest.h>

#include <bridle/reins/reins.h>

#include "common.h"

/*
 * Test app without a display: the page "cart" opens with the action next.
 */

#define ACTION_PAY (REINS_ACTION_PRODUCT + 1)

REINS_ACTION_DEFINE(pay, ACTION_PAY);
REINS_TEXT_DEFINE(shop_title, "Shop");

static int payments;

static int page_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

static int broken_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return -EIO;
}

static bool main_action(struct reins_page_context *ctx, reins_action_t action)
{
	ARG_UNUSED(ctx);

	if (action == REINS_ACTION_NEXT) {
		return reins_open("shop/cart", NULL, 0) == 0;
	}
	if (action == ACTION_PAY) {
		payments++;
		return true;
	}

	return false;
}

REINS_APP_DEFINE(shop, &shop_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(shop, main, &shop_title, struct reins_no_state, .open = page_open,
		  .action = main_action);
REINS_PAGE_DEFINE(shop, cart, &shop_title, struct reins_no_state, .open = page_open);
REINS_PAGE_DEFINE(shop, broken, &shop_title, struct reins_no_state, .open = broken_open);

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	run("reins action home", 0);
	expect("\"page\":\"shop/main\"");
}

/**
 * @brief Open a page by its name
 *
 * The answer already contains the new page, so a test program does not have to wait.
 * The name of the app alone means its default page, as in reins_open().
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_open)
{
	run("reins open shop/cart", 0);
	expect("\"ok\":true");
	expect("\"page\":\"shop/cart\"");

	run("reins open shop", 0);
	expect("\"page\":\"shop/main\"");
}

/**
 * @brief Pages that do not open
 *
 * A name that does not exist is an error of the test program. If a page exists, but
 * fails to open, the answer contains the page that the user sees instead.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_open_fails)
{
	run("reins open shop/nowhere", -ENOENT);
	expect("\"ok\":false");
	expect("\"name\":\"shop/nowhere\"");

	run("reins open shop/broken", 0);
	expect("\"page\":\"shop/main\"");
}

/**
 * @brief Trigger actions, those of Reins and one of the product
 *
 * They take the same way as those of an input device, so the page gets them first.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_action)
{
	run("reins action next", 0);
	expect("\"page\":\"shop/cart\"");

	run("reins action back", 0);
	expect("\"page\":\"shop/main\"");

	payments = 0;
	run("reins action pay", 0);
	zassert_equal(payments, 1);

	run("reins action jump", -ENOENT);
	expect("\"name\":\"jump\"");
}

/**
 * @brief Ask for the screen without a display
 *
 * The dummy backend does not draw, so there is only the page and no element.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_screen)
{
	run("reins screen", 0);
	expect("\"page\":\"shop/main\"");
	expect("\"settled\":true");
	expect("\"elements\":[]");
}

ZTEST_SUITE(reins_shell, NULL, wait_for_shell, before, NULL, NULL);
