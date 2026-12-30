/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/init.h>
#include <zephyr/sys/crc.h>
#include <zephyr/ztest.h>

#include <bridle/script/fs.h>

#include "common.h"

#define TEXT_A "print('first')\n"
#define TEXT_B "print('second')\n"

static uint32_t crc_of(const char *text)
{
	return crc32_ieee((const uint8_t *)text, strlen(text));
}

static void begin(const char *name, const char *text)
{
	const struct arg args[] = {
		{.name = "name", .type = ARG_TEXT, .data = name, .size = strlen(name)},
		INTEGER("size", strlen(text)),
		INTEGER("crc", crc_of(text)),
	};

	call_script("begin", args, ARRAY_SIZE(args));
}

static void send(const char *text, size_t offset, size_t size)
{
	CALL("write", INTEGER("offset", offset), BYTES("data", &text[offset], size));
}

static void upload(const char *name, const char *text)
{
	begin(name, text);
	expect_result();
	send(text, 0, 5);
	expect_result();
	send(text, 5, strlen(text) - 5);
	expect_result();
	CALL_NONE("finish");
	expect_result();
}

static void run_and_expect(const char *name, const char *line)
{
	uint32_t run;

	prints[0] = '\0';
	run = start_script(name);
	zassert_str_equal(wait_state(run), "done");
	zassert_str_equal(prints, line);
}

static void before_test(void *fixture)
{
	ARG_UNUSED(fixture);

	new_session();
	(void)script_fs_remove("blink");
	(void)script_fs_remove("hello");
}

ZTEST_SUITE(script_rpc_files, NULL, NULL, before_test, NULL, NULL);

ZTEST(script_rpc_files, test_upload_and_delete)
{
	upload("blink", TEXT_A);
	run_and_expect("blink", "first\n");
	upload("blink", TEXT_B);
	run_and_expect("blink", "second\n");

	CALL("delete", TEXT("name", "blink"));
	expect_result();
	CALL("delete", TEXT("name", "blink"));
	expect_error(RPC_ERROR_NOT_FOUND, "name");
	CALL("start", TEXT("name", "blink"));
	expect_error(RPC_ERROR_NOT_FOUND, "name");
}

/* A broken transfer never changes the script. */
ZTEST(script_rpc_files, test_broken_upload)
{
	struct fs_dirent entry;

	upload("blink", TEXT_A);

	begin("blink", TEXT_B);
	send(TEXT_B, 0, 5);
	send(TEXT_B, 0, 5);
	expect_error(RPC_ERROR_BAD_STATE, "offset");
	CALL_NONE("finish");
	expect_error(RPC_ERROR_BAD_STATE, NULL);

	/* The client is lost. */
	break_connection(&one);
	k_msleep(LOST_MS + LOST_MS / 3);
	zassert_equal(fs_stat(CONFIG_SCRIPT_FS_PATH "/.upload-rpc", &entry), -ENOENT);
	open_session(&one);
	send(TEXT_B, 5, 5);
	expect_error(RPC_ERROR_BAD_STATE, NULL);
	run_and_expect("blink", "first\n");

	/* A wrong checksum */
	CALL("begin", TEXT("name", "blink"), INTEGER("size", strlen(TEXT_B)), INTEGER("crc", 1));
	send(TEXT_B, 0, strlen(TEXT_B));
	CALL_NONE("finish");
	expect_error(RPC_ERROR_FAILED, "crc");
	run_and_expect("blink", "first\n");

	/* More data than the size */
	CALL("begin", TEXT("name", "blink"), INTEGER("size", 2), INTEGER("crc", 1));
	send(TEXT_B, 0, 5);
	expect_error(RPC_ERROR_OUT_OF_RANGE, "data");

	CALL("begin", TEXT("name", "../blink"), INTEGER("size", 2), INTEGER("crc", 1));
	expect_error(RPC_ERROR_BAD_PARAM, "name");
}

#define SCRIPT_PATH(_name) CONFIG_SCRIPT_FS_PATH "/" _name CONFIG_SCRIPT_FS_EXTENSION

static void write_file(const char *path, const char *text)
{
	struct fs_file_t file;

	(void)fs_mkdir(CONFIG_SCRIPT_FS_PATH);
	fs_file_t_init(&file);
	zassert_ok(fs_open(&file, path, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC));
	zassert_equal(fs_write(&file, text, strlen(text)), strlen(text));
	zassert_ok(fs_close(&file));
}

/* The start of the device removes it too: MCUmgr needs the space without a call of the RPC. */
static bool gone_at_start;

static int leave_upload_file(void)
{
	static struct fs_file_t file;

	(void)fs_mkdir(CONFIG_SCRIPT_FS_PATH);
	fs_file_t_init(&file);
	if (fs_open(&file, CONFIG_SCRIPT_FS_PATH "/.upload-rpc", FS_O_CREATE | FS_O_WRITE) == 0) {
		(void)fs_close(&file);
	}

	return 0;
}

static int look_for_upload_file(void)
{
	static struct fs_dirent entry;

	gone_at_start = fs_stat(CONFIG_SCRIPT_FS_PATH "/.upload-rpc", &entry) == -ENOENT;

	return 0;
}

/* Before and after the script engine */
SYS_INIT(leave_upload_file, APPLICATION, 0);
SYS_INIT(look_for_upload_file, APPLICATION, 99);

ZTEST(script_rpc_files, test_old_upload_file_at_start)
{
	zassert_true(gone_at_start);
}

/* A file that cannot be loaded does not give way to the script of the firmware. */
ZTEST(script_rpc_files, test_broken_file)
{
	prints[0] = '\0';
	write_file(SCRIPT_PATH("hello"), "");
	CALL("start", TEXT("name", "hello"));
	expect_error(RPC_ERROR_FAILED, "name");
	stay(50);
	zassert_str_equal(prints, "");
	/* No claim stays. */
	call_other();
	expect_result();
	zassert_ok(fs_unlink(SCRIPT_PATH("hello")));
}

/* A reset during an upload leaves the file of the upload. */
ZTEST(script_rpc_files, test_old_upload_file)
{
	struct fs_dirent entry;

	write_file(CONFIG_SCRIPT_FS_PATH "/.upload-rpc", TEXT_A);
	CALL("list", INTEGER("index", 0));
	expect_result();
	zassert_equal(fs_stat(CONFIG_SCRIPT_FS_PATH "/.upload-rpc", &entry), -ENOENT);
}

ZTEST(script_rpc_files, test_version_of_a_file)
{
	uint32_t run;

	upload("blink", TEXT_B);
	/* The files come first. */
	CALL("list", INTEGER("index", 0));
	expect_result();
	zassert_str_equal(result_text("name"), "blink");
	zassert_true(result_bool("file"));
	zassert_equal(result_int("size"), strlen(TEXT_B));
	zassert_equal(result_int("version"), crc_of(TEXT_B));

	run = start_script("blink");
	zassert_str_equal(wait_state(run), "done");
	CALL("result", INTEGER("run", run));
	expect_result();
	zassert_equal(result_int("version"), crc_of(TEXT_B));
}

/* A wrong name does not end the upload. */
ZTEST(script_rpc_files, test_wrong_name_during_an_upload)
{
	begin("blink", TEXT_A);
	expect_result();
	begin("../blink", TEXT_B);
	expect_error(RPC_ERROR_BAD_PARAM, "name");
	send(TEXT_A, 0, strlen(TEXT_A));
	expect_result();
	CALL_NONE("finish");
	expect_result();
}

ZTEST(script_rpc_files, test_no_upload_during_a_script)
{
	upload("blink", TEXT_A);

	begin("blink", TEXT_B);
	zassert_ok(script_start(script_find("wait")));
	send(TEXT_B, 0, strlen(TEXT_B));
	expect_error(RPC_ERROR_BUSY, NULL);
	CALL("delete", TEXT("name", "blink"));
	expect_error(RPC_ERROR_BUSY, NULL);
	zassert_ok(script_stop());
	stay(50);

	/* The upload continues where it was. */
	send(TEXT_B, 0, strlen(TEXT_B));
	expect_result();
	CALL_NONE("finish");
	expect_result();
	run_and_expect("blink", "second\n");
}
