/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The shell commands with scripts from files */

#include <string.h>

#include <zephyr/drivers/flash.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_dummy.h>
#include <zephyr/storage/flash_map.h>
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
