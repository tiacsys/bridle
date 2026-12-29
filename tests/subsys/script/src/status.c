/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The status of the running script */

#include <errno.h>
#include <string.h>

#include "common.h"

static struct script_status status;
static struct script_strand strands[CONFIG_SCRIPT_STATUS_STRANDS];

/* Wait until the script printed something, and until it waits or calculates. */
static void read_status(void)
{
	zassert_true(WAIT_FOR(output[0] != '\0', 5000000, k_msleep(1)));
	k_msleep(50);
	zassert_ok(script_status_get(&status, strands, ARRAY_SIZE(strands)));
}

static void check_strand(int index, int line, const char *wait)
{
	zassert_equal(strands[index].line, line, "%d: line %d", index, strands[index].line);
	if (wait == NULL) {
		zassert_is_null(strands[index].wait, "%d: %s", index, strands[index].wait);
	} else {
		zassert_not_null(strands[index].wait, "%d", index);
		zassert_str_equal(strands[index].wait, wait);
	}
}

static void end(void)
{
	zassert_ok(script_abort());
	wait_for_end();
}

ZTEST(script, test_status_of_waits)
{
	start("local function never() return false end\n"
	      "function main()\n"
	      "    local h = spawn(function()\n"
	      "        sleep(9)\n"
	      "    end)\n"
	      "    parallel(function()\n"
	      "        wait_until(never)\n"
	      "    end, function()\n"
	      "        print('ready')\n"
	      "        h:join()\n"
	      "    end)\n"
	      "end");
	read_status();
	zassert_str_equal(status.name, "test");
	zassert_equal(status.phase, SCRIPT_PHASE_MAIN);
	zassert_false(status.ending);
	zassert_equal(status.strand_count, 4);
	check_strand(0, 6, "parallel");
	check_strand(1, 4, "sleep");
	check_strand(2, 7, "wait_until");
	check_strand(3, 10, "join");

	/* A small array gets only the first strands. */
	memset(strands, 0, sizeof(strands));
	zassert_ok(script_status_get(&status, strands, 1));
	zassert_equal(status.strand_count, 4);
	check_strand(0, 6, "parallel");
	check_strand(1, 0, NULL);
	zassert_ok(script_status_get(&status, NULL, 0));

	end();
	zassert_equal(script_status_get(&status, strands, ARRAY_SIZE(strands)), -ESRCH);
	zassert_equal(status.strand_count, 0);
}

ZTEST(script, test_status_of_calculation)
{
	start("print('ready')\n"
	      "sleep(0)\n"
	      "local n = 0\n"
	      "while true do n = n + 1 end");
	read_status();
	zassert_equal(status.phase, SCRIPT_PHASE_LOAD);
	zassert_equal(status.strand_count, 1);
	check_strand(0, 4, NULL);
	end();

	/* A condition that calculates */
	start("print('ready')\n"
	      "wait_until(function()\n"
	      "    while true do end\n"
	      "end)");
	read_status();
	check_strand(0, 3, NULL);
	end();
}

/* The status shows a C function that needs a long time. */
ZTEST(script, test_status_of_c_function)
{
	static const char *const waits[] = {
		"sleep(0)",
		"wait_until(function() return true end)",
		"pcall(wait_until, function() end, {timeout = 0})",
		"parallel()",
	};
	char text[128];

	ARRAY_FOR_EACH(waits, i) {
		snprintk(text, sizeof(text), "%s print('ready') event.block(200)", waits[i]);
		start(text);
		read_status();
		check_strand(0, 1, NULL);
		zassert_ok(script_stop());
		zassert_ok(script_status_get(&status, strands, ARRAY_SIZE(strands)));
		zassert_true(status.ending);
		wait_for_end();
	}

	/* A C function without a line */
	start("spawn(event.now) print('ready') event.block(200)");
	read_status();
	zassert_equal(status.strand_count, 2);
	check_strand(1, 0, "start");
	wait_for_end();
}

ZTEST(script, test_status_of_phases)
{
	start("function setup()\n"
	      "    print('ready') sleep(9)\n"
	      "end\n"
	      "function main() end\n"
	      "function teardown()\n"
	      "    print('end')\n"
	      "    sleep(9)\n"
	      "end");
	read_status();
	zassert_equal(status.phase, SCRIPT_PHASE_SETUP);
	check_strand(0, 2, "sleep");

	output[0] = '\0';
	zassert_ok(script_stop());
	read_status();
	zassert_equal(status.phase, SCRIPT_PHASE_TEARDOWN);
	zassert_equal(status.strand_count, 1);
	zassert_false(status.ending);
	check_strand(0, 7, "sleep");
	end();

	zassert_str_equal(script_phase_name(SCRIPT_PHASE_LOAD), "load");
	zassert_str_equal(script_phase_name(SCRIPT_PHASE_SETUP), "setup");
	zassert_str_equal(script_phase_name(SCRIPT_PHASE_MAIN), "main");
	zassert_str_equal(script_phase_name(SCRIPT_PHASE_TEARDOWN), "teardown");
}

/* An interrupt reads the status while strands and scripts start and end. */
static struct {
	uint32_t reads;
	uint32_t with_strands;
	uint32_t errors;
} watch;

static void read_in_interrupt(struct k_timer *timer)
{
	static struct script_strand copy[CONFIG_SCRIPT_STATUS_STRANDS];
	struct script_status now;

	ARG_UNUSED(timer);

	if (script_status_get(&now, copy, ARRAY_SIZE(copy)) != 0) {
		return;
	}
	watch.reads++;
	watch.with_strands += now.strand_count > 0;
	watch.errors += now.strand_count > ARRAY_SIZE(copy) || now.phase > SCRIPT_PHASE_TEARDOWN;
	/*
	 * The first character of the name says how many lines the script can have. A name
	 * such as "endless_pcall" permits 53 lines.
	 */
	for (size_t i = 0; i < MIN(now.strand_count, ARRAY_SIZE(copy)); i++) {
		watch.errors += copy[i].line < 0 || copy[i].line > now.name[0] - '0';
		watch.errors += copy[i].wait != NULL && strlen(copy[i].wait) > 10;
	}
}

static K_TIMER_DEFINE(watch_timer, read_in_interrupt, NULL);

void watch_status(void)
{
	memset(&watch, 0, sizeof(watch));
	k_timer_start(&watch_timer, K_TICKS(1), K_TICKS(1));
}

void end_watch_status(void)
{
	k_timer_stop(&watch_timer);
	TC_PRINT("%u reads, %u with strands\n", watch.reads, watch.with_strands);
	zassert_true(watch.with_strands > 0);
	zassert_equal(watch.errors, 0, "%u", watch.errors);
}

ZTEST(script, test_status_in_interrupt)
{
	static const char *const texts[] = {
		"for i = 1, 5 do parallel(function() sleep(0) end, function() sleep(0) end) end",
		"function main()\nfor i = 1, 20 do\nlocal h = spawn(function()\nsleep(9) end)\n"
		"sleep(0) h:cancel()\nend\nend",
	};
	static const char lines[] = {'1', '7'};

	watch_status();
	for (int i = 0; i < (IS_ENABLED(CONFIG_ARCH_POSIX) ? 6 : 20); i++) {
		char name[2] = {lines[i % 2]};
		struct script script = {
			.name = name,
			.text = texts[i % 2],
			.size = strlen(texts[i % 2]),
		};

		zassert_ok(script_start(&script));
		wait_for_end();
		/* From here on, the name is not valid. */
		name[0] = '\0';
		zassert_equal(report.result, SCRIPT_DONE, "%s", message);
	}
	end_watch_status();
}
