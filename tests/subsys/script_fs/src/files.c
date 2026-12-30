/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Scripts from files, without a transfer */

#include <errno.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include "common.h"

#define LONG_NAME "a_name_with_thirty_two_character"

static char large[CONFIG_SCRIPT_FS_MAX_SIZE + 1];

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	clean();
}

ZTEST_SUITE(script_fs, NULL, NULL, before, NULL, NULL);

ZTEST(script_fs, test_run_file)
{
	write_text(FOLDER "/blink.lua", "print('blink')");

	zassert_true(script_fs_exists("blink"));
	zassert_str_equal(run_file("blink"), "blink\n");
}

ZTEST(script_fs, test_no_file)
{
	zassert_false(script_fs_exists("blink"));
	zassert_equal(script_fs_start("blink"), -ENOENT);
}

ZTEST(script_fs, test_names)
{
	zassert_equal(strlen(LONG_NAME), SCRIPT_FS_NAME_MAX);
	zassert_true(script_fs_name_is_valid(LONG_NAME));
	zassert_true(script_fs_name_is_valid("A-1_b.c"));
	zassert_false(script_fs_name_is_valid(LONG_NAME "x"));
	zassert_false(script_fs_name_is_valid(""));
	zassert_false(script_fs_name_is_valid(".a"));
	zassert_false(script_fs_name_is_valid(".."));
	zassert_false(script_fs_name_is_valid("a/b"));
	zassert_false(script_fs_name_is_valid("a b"));

	/* A name cannot lead to a file outside of the folder. */
	write_text("/lfs/outside.lua", "print('outside')");
	zassert_false(script_fs_exists("../outside"));
	zassert_equal(script_fs_start("../outside"), -ENOENT);
	zassert_ok(fs_unlink("/lfs/outside.lua"));
}

ZTEST(script_fs, test_empty_and_large)
{
	write_text(FOLDER "/empty.lua", "");
	zassert_equal(script_fs_start("empty"), -ENODATA);

	memset(large, ' ', sizeof(large));
	write_file(FOLDER "/large.lua", large, sizeof(large));
	zassert_equal(script_fs_start("large"), -EFBIG);

	write_file(FOLDER "/large.lua", large, sizeof(large) - 1);
	run_file("large");
}

ZTEST(script_fs, test_bytecode_is_refused)
{
	write_text(FOLDER "/code.lua", "\x1bLua");

	zassert_ok(script_fs_start("code"));
	zassert_equal(wait_end(), SCRIPT_FAILED);
	zassert_not_null(strstr(message, "binary"), "%s", message);
}

ZTEST(script_fs, test_install)
{
	char text[32] = {0};

	write_text("/lfs/new", "print('one')");
	zassert_ok(script_fs_install("/lfs/new", "blink"));
	zassert_str_equal(run_file("blink"), "one\n");
	zassert_equal(read_text("/lfs/new", text, sizeof(text)), -ENOENT);

	write_text("/lfs/new", "print('two')");
	zassert_ok(script_fs_install("/lfs/new", "blink"));
	zassert_str_equal(run_file("blink"), "two\n");

	/* A file that cannot be a script leaves the old script. */
	write_text("/lfs/new", "");
	zassert_equal(script_fs_install("/lfs/new", "blink"), -ENODATA);
	memset(large, ' ', sizeof(large));
	write_file("/lfs/new", large, sizeof(large));
	zassert_equal(script_fs_install("/lfs/new", "blink"), -EFBIG);
	zassert_equal(script_fs_install("/lfs/new", "../blink"), -EINVAL);
	zassert_str_equal(run_file("blink"), "two\n");
	zassert_ok(fs_unlink("/lfs/new"));
}

ZTEST(script_fs, test_remove)
{
	write_text(FOLDER "/blink.lua", "x = 1");
	zassert_ok(script_fs_remove("blink"));
	zassert_false(script_fs_exists("blink"));
	zassert_equal(script_fs_remove("blink"), -ENOENT);
	zassert_equal(script_fs_remove("../blink"), -ENOENT);
}

ZTEST(script_fs, test_replace_while_running)
{
	write_text(FOLDER "/loop.lua", "function main() print('one') repeat until false end\n"
				       "function teardown() print('teardown of one') end");
	output[0] = '\0';
	zassert_ok(script_fs_start("loop"));
	k_msleep(100);

	write_text("/lfs/new", "print('two')");
	zassert_ok(script_fs_install("/lfs/new", "loop"));
	zassert_equal(script_fs_start("loop"), -EBUSY);
	zassert_equal(script_fs_start("nothing"), -ENOENT);

	zassert_ok(script_stop());
	zassert_equal(wait_end(), SCRIPT_STOPPED);
	zassert_str_equal(output, "one\nteardown of one\n");
	zassert_str_equal(run_file("loop"), "two\n");
}

ZTEST(script_fs, test_listener_starts_next_file)
{
	write_text(FOLDER "/first.lua", "x = 1");
	write_text(FOLDER "/second.lua", "x = 2");

	chain = "second";
	zassert_ok(script_fs_start("first"));
	zassert_equal(wait_end(), SCRIPT_DONE);
	zassert_equal(wait_end(), SCRIPT_DONE);
	/* The report of the first script has its name, although the next one started. */
	zassert_str_equal(ended, "first second ");
}

static void count(const char *name, void *user_data)
{
	zassert_true(strcmp(name, "a") == 0 || strcmp(name, "b") == 0, "%s", name);
	(*(int *)user_data)++;
}

ZTEST(script_fs, test_foreach)
{
	int found = 0;

	write_text(FOLDER "/a.lua", "x = 1");
	write_text(FOLDER "/b.lua", "x = 1");
	write_text(FOLDER "/c.txt", "x = 1");
	write_text(FOLDER "/.d.lua", "x = 1");
	write_text(FOLDER "/.upload", "x = 1");

	zassert_ok(script_fs_foreach(count, &found));
	zassert_equal(found, 2);
}
