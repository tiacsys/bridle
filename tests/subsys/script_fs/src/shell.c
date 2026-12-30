/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The shell commands with scripts from files */

#include <string.h>
#include <time.h>

#include <zephyr/drivers/flash.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_dummy.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/clock.h>
#include <zephyr/ztest.h>

#include "common.h"

FS_FSTAB_DECLARE_ENTRY(DT_PATH(fstab, lfs));

static const char *command(const char *line, int expected)
{
	const struct shell *sh = shell_backend_dummy_get_ptr();
	size_t size;

	shell_backend_dummy_clear_output(sh);
	zassert_equal(shell_execute_cmd(sh, line), expected, "%s", line);
	k_msleep(100);

	return shell_backend_dummy_get_output(sh, &size);
}

static void *setup(void)
{
	WAIT_FOR(shell_ready(shell_backend_dummy_get_ptr()), USEC_PER_SEC, k_msleep(1));

	return NULL;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	clean();
}

ZTEST_SUITE(script_fs_shell, NULL, setup, before, NULL, NULL);

ZTEST(script_fs_shell, test_file_hides_firmware)
{
	const char *text;

	text = command("script list", 0);
	zassert_not_null(strstr(text, "same_name (firmware)\r\n"), "%s", text);
	zassert_not_null(strstr(command("script start same_name", 0), "from the firmware"));

	write_text(FOLDER "/same_name.lua", "print('from the file')");
	text = command("script list", 0);
	zassert_not_null(strstr(text, "same_name (firmware, hidden by a file)"), "%s", text);
	zassert_not_null(strstr(text, "same_name (file)"), "%s", text);
	zassert_not_null(strstr(command("script start same_name", 0), "from the file"));
}

ZTEST(script_fs_shell, test_log)
{
	const char *text;

	command("script start same_name", 0);
	text = command("script log", 0);
	zassert_not_null(strstr(text, "restart"), "%s", text);
	zassert_not_null(strstr(text, "same_name"), "%s", text);
	zassert_not_null(strstr(text, " s  done"), "%s", text);
}

/* With a clock that is set, a record has the date. Control characters show as "?". */
ZTEST(script_fs_shell, test_log_date_and_control_characters)
{
	const struct timespec date = {.tv_sec = 1893553445}; /* 2030-01-02 03:04:05 */
	const struct timespec unset = {0};
	const char *text;

	zassert_ok(sys_clock_settime(SYS_CLOCK_REALTIME, &date));
	write_text(FOLDER "/fake.lua", "error('a\\r\\n  9  fake')");
	command("script start fake", 0);
	text = command("script log", 0);
	zassert_ok(sys_clock_settime(SYS_CLOCK_REALTIME, &unset));

	zassert_not_null(strstr(text, " 2030-01-02 03:04:05 "), "%s", text);
	zassert_not_null(strstr(text, "failed: fake:1: a??  9  fake"), "%s", text);
}

ZTEST(script_fs_shell, test_running_and_errors)
{
	const char *text;

	write_text(FOLDER "/loop.lua", "while true do end");
	write_text(FOLDER "/empty.lua", "");

	command("script start loop", 0);
	text = command("script list", 0);
	zassert_not_null(strstr(text, "loop (file) (running)"), "%s", text);
	zassert_not_null(strstr(command("script start loop", -EBUSY), "another script runs"));
	zassert_not_null(strstr(command("script start same_name", -EBUSY), "another script runs"));
	command("script stop", 0);

	zassert_not_null(strstr(command("script start empty", -ENODATA), "is empty"));
	/* A bad file does not stop the script of the firmware with the same name. */
	write_text(FOLDER "/same_name.lua", "");
	text = command("script start same_name", 0);
	zassert_not_null(strstr(text, "is empty"), "%s", text);
	zassert_not_null(strstr(text, "from the firmware"), "%s", text);
	zassert_not_null(strstr(command("script start nothing", -ENOENT), "there is no script"));
}

/* Erase the flash under the mounted file system. */
ZTEST(script_fs_shell, test_damaged_file_system)
{
	struct fs_mount_t *mount = &FS_FSTAB_ENTRY(DT_PATH(fstab, lfs));
	const struct flash_area *area;
	const char *text;

	write_text(FOLDER "/same_name.lua", "print('from the file')");
	zassert_ok(flash_area_open(PARTITION_ID(scripts_partition), &area));
	zassert_ok(flash_area_flatten(area, 0, area->fa_size));

	text = command("script start same_name", 0);
	TC_PRINT("%s", text);
	zassert_not_null(strstr(text, "from the"), "%s", text);

	/* The next mount formats the file system again. */
	zassert_ok(fs_unmount(mount));
	zassert_ok(fs_mount(mount));
	zassert_not_null(strstr(command("script start same_name", 0), "from the firmware"));
	flash_area_close(area);
}

/* A script from a file gets values too. */
ZTEST(script_fs_shell, test_params)
{
	const char *text;

	write_text(FOLDER "/dose.lua", "params = { n = 1 }\nfunction main() print(params.n) end\n");
	text = command("script start dose n=2", 0);
	zassert_not_null(strstr(text, "[dose] 2"), "%s", text);
	text = command("script log", 0);
	zassert_not_null(strstr(text, "     params: n=2\r\n"), "%s", text);
	/* A wrong start does not fall back to another script. */
	write_text(FOLDER "/same_name.lua", "print('from the file')");
	text = command("script start same_name abcdefghijklmnopqrstuvwxyz0123456=1", -ENAMETOOLONG);
	zassert_is_null(strstr(text, "from the"), "%s", text);
}
