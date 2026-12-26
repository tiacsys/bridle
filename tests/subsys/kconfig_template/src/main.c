/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <zephyr/ztest.h>

/**
 * @defgroup bridle_kconfig_template_tests Kconfig Template Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/**
 * @brief Test the options of a subsystem without a thread
 *
 * @ingroup bridle_kconfig_template_tests
 */
ZTEST(kconfig_template, test_plain)
{
	zassert_equal(CONFIG_TEST_PLAIN_INIT_PRIORITY, CONFIG_APPLICATION_INIT_PRIORITY);

#if defined(CONFIG_TEST_PLAIN_THREAD_STACK_SIZE) || defined(CONFIG_TEST_PLAIN_THREAD_PRIORITY)
	zassert_unreachable("thread options without the thread template");
#endif
}

/**
 * @brief Test the options of a subsystem with a thread
 *
 * @ingroup bridle_kconfig_template_tests
 */
ZTEST(kconfig_template, test_threaded)
{
	zassert_equal(CONFIG_TEST_THREADED_INIT_PRIORITY, CONFIG_APPLICATION_INIT_PRIORITY);
	zassert_equal(CONFIG_TEST_THREADED_THREAD_STACK_SIZE, 1024);
	zassert_equal(CONFIG_TEST_THREADED_THREAD_PRIORITY, 10);
}

/**
 * @brief Test that a subsystem can replace the defaults of the templates
 *
 * @ingroup bridle_kconfig_template_tests
 */
ZTEST(kconfig_template, test_tuned)
{
	zassert_equal(CONFIG_TEST_TUNED_INIT_PRIORITY, 42);
	zassert_equal(CONFIG_TEST_TUNED_THREAD_STACK_SIZE, 2048);
	zassert_equal(CONFIG_TEST_TUNED_THREAD_PRIORITY, 10);
}

/**
 * @brief Test that a disabled subsystem has no options
 *
 * @ingroup bridle_kconfig_template_tests
 */
ZTEST(kconfig_template, test_disabled)
{
#if defined(CONFIG_TEST_DISABLED_INIT_PRIORITY) || defined(CONFIG_TEST_DISABLED_LOG_LEVEL) ||      \
	defined(CONFIG_TEST_DISABLED_THREAD_STACK_SIZE)
	zassert_unreachable("options of a disabled subsystem");
#endif
	zassert_false(IS_ENABLED(CONFIG_TEST_DISABLED_SHELL));
}

/**
 * @brief Test the shell and log options
 *
 * The shell commands are off, unless the subsystem has another default. Without a shell
 * or without logging, the options do not exist.
 *
 * @ingroup bridle_kconfig_template_tests
 */
ZTEST(kconfig_template, test_shell_log)
{
	zassert_false(IS_ENABLED(CONFIG_TEST_PLAIN_SHELL));
	zassert_equal(IS_ENABLED(CONFIG_TEST_TUNED_SHELL), IS_ENABLED(CONFIG_SHELL));

#if defined(CONFIG_LOG)
	zassert_equal(CONFIG_TEST_PLAIN_LOG_LEVEL, LOG_LEVEL_DBG);
	zassert_equal(CONFIG_TEST_THREADED_LOG_LEVEL, CONFIG_LOG_DEFAULT_LEVEL);
#elif defined(CONFIG_TEST_PLAIN_LOG_LEVEL)
	zassert_unreachable("log level without logging");
#endif
}

ZTEST_SUITE(kconfig_template, NULL, NULL, NULL, NULL, NULL);
