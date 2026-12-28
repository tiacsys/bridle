/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/fatal.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>
#include <zephyr/ztest_error_hook.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

/**
 * @defgroup bridle_reins_home_fails_tests Reins Home Page Failure Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

static int home_calls;

REINS_TEXT_DEFINE(yard_title, "Yard");

static int gate_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	home_calls++;
	if (IS_ENABLED(CONFIG_TEST_HOME_OPENS_ONCE) && home_calls == 1) {
		return 0;
	}

#if defined(CONFIG_REINS_HOME_FAILURE_PANIC)
	ztest_set_fault_valid(true);
#endif

	return -EIO;
}

static int shed_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return -EIO;
}

REINS_APP_DEFINE(yard, &yard_title, "gate", struct reins_no_state);
REINS_PAGE_DEFINE(yard, gate, &yard_title, struct reins_no_state, .open = gate_open);
REINS_PAGE_DEFINE(yard, shed, &yard_title, struct reins_no_state, .open = shed_open);

#if defined(CONFIG_REINS_HOME_FAILURE_PANIC)

static K_SEM_DEFINE(panicked, 0, 1);

void ztest_post_fatal_error_hook(unsigned int reason, const struct arch_esf *esf)
{
	ARG_UNUSED(esf);

	if (reason == K_ERR_KERNEL_PANIC) {
		k_sem_give(&panicked);
	}
}

/**
 * @brief Reins stops with a fatal error, if the product has selected this
 *
 * @ingroup bridle_reins_home_fails_tests
 */
ZTEST(reins_home_fails, test_panic)
{
	zassert_ok(k_sem_take(&panicked, K_SECONDS(5)));
	zassert_str_equal(test_backend_visible(), "");
	zassert_equal(test_backend_containers(), 0);
}

#else

/**
 * @brief Only Reins switches off, and refuses all requests from then on
 *
 * @ingroup bridle_reins_home_fails_tests
 */
ZTEST(reins_home_fails, test_off)
{
	reins_dummy_sync();

	if (IS_ENABLED(CONFIG_TEST_HOME_OPENS_ONCE)) {
		zassert_str_equal(test_backend_visible(), "yard/gate");
		zassert_str_equal(reins_dummy_status_bar(), "Yard | --:--");

		/* The home page has to close first, and does not open again. */
		test_backend_fail_create(1);
		zassert_ok(reins_open("yard/shed", NULL, 0));
		reins_dummy_sync();
		zassert_equal(home_calls, 2);
	} else {
		zassert_equal(home_calls, 1);
	}

	zassert_str_equal(test_backend_visible(), "");
	zassert_equal(test_backend_containers(), 0);
	/* Its control would not work any more. */
	zassert_str_equal(reins_dummy_status_bar(), "");

	zassert_equal(reins_open("yard/shed", NULL, 0), -ENODEV);
	zassert_equal(reins_replace("yard/shed", NULL, 0), -ENODEV);
	zassert_equal(reins_back(), -ENODEV);
	zassert_equal(reins_home(), -ENODEV);
	zassert_false(reins_dummy_action(REINS_ACTION_HOME));
	zassert_false(reins_dummy_action(REINS_ACTION_BACK));
}

#endif /* CONFIG_REINS_HOME_FAILURE_PANIC */

ZTEST_SUITE(reins_home_fails, NULL, NULL, NULL, NULL, NULL);
