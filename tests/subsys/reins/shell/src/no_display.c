/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/reins.h>

#include "common.h"
#include "test_backend.h"

/*
 * Test app without a display: the page "cart" opens with the action next.
 */

#define ACTION_PAY (REINS_ACTION_PRODUCT + 1)

REINS_ACTION_DEFINE(pay, ACTION_PAY);
REINS_TEXT_DEFINE(shop_title, "Shop");
REINS_TEXT_PLURAL_DEFINE(shop_items, "One item", "%d items");
REINS_LANGUAGE_DEFINE(de, "Deutsch");
REINS_TRANSLATION_DEFINE(de, shop_title, "Laden");
REINS_TRANSLATION_PLURAL_DEFINE(de, shop_items, .one = "Ein Ding", .other = "%d Dinge");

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

static void end_handler(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	reins_backend_transition_done();
}

static K_TIMER_DEFINE(end_timer, end_handler, NULL);

/**
 * @brief Verify that the commands wait for the end of a transition.
 *
 * @details
 * Act:
 * - Open "shop/cart" with a transition of 100 ms.
 * - Something else opens it, and in the meantime a command triggers the action back.
 * - Trigger the action while the transition does not end.
 *
 * Assert:
 * - The command answers after 100 ms.
 * - The action goes to the new page, so "shop/main" is open after it.
 * - The command fails after the timeout, and the page has not received the action.
 *
 * @see CONFIG_REINS_SHELL_TIMEOUT
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_transition)
{
	int64_t start = k_uptime_get();

	test_backend_transitions(true);
	k_timer_start(&end_timer, K_MSEC(100), K_NO_WAIT);
	run("reins open shop/cart", 0);
	expect("\"page\":\"shop/cart\",\"settled\":true");
	zassert_true(k_uptime_get() - start >= 100);

	k_timer_start(&end_timer, K_MSEC(100), K_MSEC(100));
	run("reins action home", 0);
	zassert_ok(reins_open("shop/cart", NULL, 0));
	k_sleep(K_MSEC(10));
	run("reins action back", 0);
	expect("\"page\":\"shop/main\"");
	k_timer_stop(&end_timer);

	zassert_ok(reins_open("shop/cart", NULL, 0));
	k_sleep(K_MSEC(10));
	run("reins action back", -EBUSY);
	expect("\"ok\":false");
	test_backend_transitions(false);
	test_backend_end_transition();
	run("reins screen", 0);
	expect("\"page\":\"shop/cart\"");
}

/**
 * @brief The answer says which dialog is visible
 *
 * A test program answers it with the same actions as a user.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_dialog)
{
	static const struct reins_dialog dialog = {
		.kind = REINS_DIALOG_CONFIRM,
		.title = "Pay now?",
	};
	int id = reins_dialog_open_system(&dialog, 0);

	zassert_true(id > 0);
	run("reins screen", 0);
	expect("\"dialog\":{\"kind\":\"confirm\",\"system\":true}");
	/* The user has to answer first. */
	run("reins action home", 0);
	expect("\"page\":\"shop/main\"");

	zassert_ok(reins_dialog_close(id));
	run("reins screen", 0);
	expect_not("\"dialog\"");
}

/**
 * @brief Without a way to look at texts, the command says so
 *
 * An empty list of findings would mean that all texts fit.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_fit_not_supported)
{
	run("reins fit", -ENOTSUP);
	expect("\"ok\":false,\"supported\":false");
}

/**
 * @brief Show and change the language
 *
 * The answer has the current language and those of the image.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_language)
{
	run("reins language", 0);
	expect("\"language\":\"en\",\"languages\":[{\"code\":\"de\",\"name\":\"Deutsch\"},"
	       "{\"code\":\"en\",\"name\":\"English\"}]}");

	run("reins language de", 0);
	expect("\"page\":\"shop/main\"");
	expect("\"language\":\"de\"");
	zassert_str_equal(reins_language_get()->code, "de");

	run("reins language fr", -ENOENT);
	expect("\"ok\":false,\"error\":\"Language does not exist\",\"name\":\"fr\"");
	zassert_str_equal(reins_language_get()->code, "de");

	run("reins language en", 0);
}

/**
 * @brief Show another language for a moment
 *
 * A test program can look at a page in all languages, and nothing is left of it.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_preview)
{
	run("reins preview de", 0);
	expect("\"language\":\"de\"");
	run("reins preview", 0);
	expect("\"language\":\"en\"");

	run("reins preview fr", -ENOENT);
	expect("\"ok\":false,\"error\":\"Language does not exist\",\"name\":\"fr\"");

	/* A choice ends it. */
	run("reins preview de", 0);
	run("reins language en", 0);
	expect("\"language\":\"en\"");
}

/**
 * @brief List the texts of the image in the current language
 *
 * A text without a translation is in English, as on the display, and the command says so.
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_texts)
{
	run("reins texts", 0);
	expect("{\"id\":\"reins_dialog_yes\",\"text\":\"Yes\"}");
	expect("{\"id\":\"shop_title\",\"text\":\"Shop\"}");
	expect("{\"id\":\"shop_items\",\"forms\":[\"%d items\",\"One item\"]}");
	expect("\"language\":\"en\",\"languages\":[{\"code\":\"de\"");

	run("reins language de", 0);
	run("reins texts", 0);
	expect("{\"id\":\"reins_dialog_yes\",\"text\":\"Yes\",\"translated\":false}");
	expect("{\"id\":\"shop_title\",\"text\":\"Laden\"}");
	expect("{\"id\":\"shop_items\",\"forms\":[\"%d Dinge\",\"Ein Ding\"]}");

	run("reins language en", 0);
}

/**
 * @brief Wait for a while, and tell the time
 *
 * @ingroup bridle_reins_shell_tests
 */
ZTEST(reins_shell, test_wait)
{
	int64_t start = k_uptime_get();

	run("reins wait 100", 0);
	expect("\"time\":");
	expect("\"stops\":false");
	zassert_true(k_uptime_get() - start >= 100);

	run("reins wait soon", -EINVAL);
	expect("\"name\":\"soon\"");
	run("reins wait -5", -EINVAL);
}

ZTEST_SUITE(reins_shell, NULL, wait_for_shell, before, NULL, NULL);
