/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* After a successful stop or abort, the report never says that the script is done. */

#include <errno.h>
#include <string.h>

#include "common.h"

/* The request comes from the listener, in the last statement. */
static void check_request(const char *text, enum script_result stopped, const char *lines)
{
	request = script_stop;
	request_rc = -1;
	start(text);
	wait_for_end();
	zassert_ok(request_rc);
	zassert_equal(report.result, stopped, "%s: %s", text, script_result_name(report.result));
	zassert_str_equal(output, lines, "%s: %s", text, output);

	request = script_abort;
	request_rc = -1;
	start(text);
	wait_for_end();
	zassert_ok(request_rc);
	zassert_equal(report.result, SCRIPT_ABORTED, "%s: %s", text,
		      script_result_name(report.result));
}

ZTEST(script, test_request_in_last_statement)
{
	check_request("print('now')", SCRIPT_STOPPED, "now\n");
	check_request("function main() print('now') end", SCRIPT_STOPPED, "now\n");
	check_request("function main() print('now') end function teardown() print('end') end",
		      SCRIPT_STOPPED, "now\nend\n");
	check_request("function teardown() print('now') end", SCRIPT_STOPPED, "now\n");
	check_request("function teardown() print('now') sleep(0.05) print('end') end",
		      SCRIPT_STOPPED, "now\nend\n");

	/* An error comes before a stop, and an abort comes before an error. */
	check_request("function main() error('a') end function teardown() print('now') end",
		      SCRIPT_FAILED, "now\n");
}

/* A short script needs less time. */
#define TIMER_TICKS (IS_ENABLED(CONFIG_NO_OPTIMIZATIONS) ? 10 : 2)
#define PART_STEP   (IS_ENABLED(CONFIG_NO_OPTIMIZATIONS) ? 5 : 1)

static int (*timer_request)(void);
static int timer_rc;

static void on_timer(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	timer_rc = timer_request();
}

static K_TIMER_DEFINE(request_timer, on_timer, NULL);

/*
 * Start the timer, and use a part of its time. It takes up to one tick more, and the last
 * parts are longer.
 */
static void start_timer(int (*function)(void), int part)
{
	timer_request = function;
	timer_rc = 1;
	k_sleep(K_TICKS(1));
	k_timer_start(&request_timer, K_TICKS(TIMER_TICKS), K_NO_WAIT);
	k_busy_wait(k_ticks_to_us_floor32(TIMER_TICKS + 2) * part / 200);
}

/* An interrupt comes at each time of a short script. */
ZTEST(script, test_request_at_any_time)
{
	static int (*const functions[])(void) = {script_stop, script_abort};

	ARRAY_FOR_EACH(functions, i) {
		int count[2] = {0};

		for (int part = 0; part < 200; part += PART_STEP) {
			start_timer(functions[i], part);
			start("function main() end function teardown() print('end') end");
			wait_for_end();
			k_timer_status_sync(&request_timer);
			if (timer_rc == 0) {
				zassert_equal(report.result,
					      i == 0 ? SCRIPT_STOPPED : SCRIPT_ABORTED, "%d: %s",
					      part, script_result_name(report.result));
			} else {
				zassert_equal(timer_rc, -ESRCH);
				zassert_equal(report.result, SCRIPT_DONE);
			}
			count[timer_rc == 0]++;
		}
		TC_PRINT("%d requests during a script, %d after it\n", count[1], count[0]);
		/* The time of native_sim continues only while the CPU waits. */
		zassert_true(IS_ENABLED(CONFIG_ARCH_POSIX) || (count[0] > 0 && count[1] > 0));
	}
}

#ifdef CONFIG_SCRIPT_REPL
static void ignore(const char *text)
{
	ARG_UNUSED(text);
}

/* A stop runs teardown(), or it comes too late. */
ZTEST(script, test_request_while_leaving_prompt)
{
	static const char text[] = "function main() end function teardown() print('end') end";
	static const struct script script = {
		.name = "test", .text = text, .size = sizeof(text) - 1};
	int count[2] = {0};

	for (int part = 0; part < 200; part += PART_STEP) {
		output[0] = '\0';
		zassert_ok(script_repl_start(&script, ignore));
		k_msleep(20);
		start_timer(script_stop, part);
		script_repl_input((const uint8_t *)"\x04", 1);
		wait_for_end();
		k_timer_status_sync(&request_timer);
		if (timer_rc == 0) {
			zassert_equal(report.result, SCRIPT_STOPPED, "%d", part);
			zassert_str_equal(output, "end\n");
		} else {
			zassert_equal(timer_rc, -ESRCH);
			zassert_equal(report.result, SCRIPT_DONE, "%d", part);
			zassert_str_equal(output, "");
		}
		count[timer_rc == 0]++;
	}
	TC_PRINT("%d requests during the prompt, %d after it\n", count[1], count[0]);
	zassert_true(IS_ENABLED(CONFIG_ARCH_POSIX) || (count[0] > 0 && count[1] > 0));
}
#endif

#ifndef CONFIG_SCRIPT_PARAMS
/* Without the feature, a script must not run with its declarations as values. */
ZTEST(script, test_without_params)
{
	expect("params = { n = 1 } print('a') function setup() print('setup') end "
	       "function main() end",
	       SCRIPT_FAILED, "a\n", "test: params needs CONFIG_SCRIPT_PARAMS");
	expect("params = 1 function main() print(params) end", SCRIPT_DONE, "1\n", "");
}
#endif
