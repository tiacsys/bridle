/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The record of the runs */

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/flash/flash_simulator.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#ifdef CONFIG_SHELL_BACKEND_DUMMY
#include <zephyr/shell/shell_dummy.h>
#endif
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/crc.h>
#include <zephyr/ztest.h>

#include <bridle/script/log.h>

#include "common.h"
#include "script_log.h"

FS_FSTAB_DECLARE_ENTRY(DT_PATH(fstab, lfs));

#define MOUNT (&FS_FSTAB_ENTRY(DT_PATH(fstab, lfs)))

static const struct device *const flash =
	DEVICE_DT_GET(DT_GPARENT(DT_PARENT(DT_NODELABEL(scripts_partition))));

/* The flash operations: each programmed byte and each erase of a block is one. */
static int writes;
static int erases;
/* The power fails before the operation with this number, or never if negative. */
static int power_left = -1;
static bool power_failed;
static uint8_t image[DT_REG_SIZE(DT_NODELABEL(scripts_partition))];
static struct script_log_record record;

/* Keep the content of the flash at the time of the power failure. */
static void operation(void)
{
	size_t size;

	if (power_left == 0 && !power_failed) {
		memcpy(image, flash_simulator_get_memory(flash, &size), sizeof(image));
		power_failed = true;
	} else if (power_left > 0) {
		power_left--;
	}
}

static int on_write(const struct device *dev, off_t offset, uint8_t data)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(offset);

	operation();
	writes++;

	return data;
}

static int on_erase(const struct device *dev, off_t offset)
{
	const struct flash_simulator_params *params = flash_simulator_get_params(dev);
	size_t size;

	operation();
	erases++;
	memset((uint8_t *)flash_simulator_get_memory(dev, &size) + offset, params->erase_value,
	       params->erase_unit);

	return 0;
}

static const struct flash_simulator_cb callbacks = {
	.write_byte = on_write,
	.erase_unit = on_erase,
};

static const struct script_log_record *read_record(uint32_t number)
{
	zassert_ok(script_log_read(number, &record), "no record %u", number);
	zassert_equal(record.number, number);

	return &record;
}

static const struct script_log_record *last_record(void)
{
	return read_record(script_log_last());
}

static void start_file(const char *name, const char *text)
{
	char path[64];

	snprintk(path, sizeof(path), "%s/%s.lua", FOLDER, name);
	write_text(path, text);
	zassert_ok(script_fs_start(name));
}

static void restart(void)
{
	zassert_ok(fs_unmount(MOUNT));
	zassert_ok(fs_mount(MOUNT));
	script_log_forget();
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	clean();
}

ZTEST_SUITE(script_log, NULL, NULL, before, NULL, NULL);

ZTEST(script_log, test_each_kind_of_end)
{
	uint32_t number = script_log_last();
	uint32_t lost = script_log_lost();

	start_file("ok", "print('ok')");
	zassert_equal(wait_end(), SCRIPT_DONE);
	zassert_equal(read_record(number + 1)->state, SCRIPT_LOG_DONE);
	zassert_str_equal(record.name, "ok");
	zassert_str_equal(record.error, "");
	zassert_equal(record.version, crc32_ieee((const uint8_t *)"print('ok')", 11));

	start_file("bad", "error('the sensor failed')");
	zassert_equal(wait_end(), SCRIPT_FAILED);
	zassert_equal(read_record(number + 2)->state, SCRIPT_LOG_FAILED);
	zassert_not_null(strstr(record.error, "bad:1: the sensor failed"), "%s", record.error);

	start_file("loop", "function main()\n"
			   "  while true do sleep(10) end\n"
			   "end");
	k_msleep(100);
	zassert_equal(last_record()->state, SCRIPT_LOG_RUNNING);
	zassert_ok(script_stop());
	zassert_equal(wait_end(), SCRIPT_STOPPED);
	zassert_equal(read_record(number + 3)->state, SCRIPT_LOG_STOPPED);
	zassert_true(record.duration_ms >= 100, "%u ms", record.duration_ms);

	zassert_ok(script_fs_start("loop"));
	zassert_ok(script_abort());
	zassert_equal(wait_end(), SCRIPT_ABORTED);
	zassert_equal(read_record(number + 4)->state, SCRIPT_LOG_ABORTED);
	zassert_equal(script_log_lost(), lost);
}

ZTEST(script_log, test_version_of_firmware_and_file)
{
	const struct script *script = script_find("same_name");
	uint32_t version;

	zassert_ok(script_start(script));
	wait_end();
	version = last_record()->version;

	write_file(FOLDER "/same_name.lua", script->text, script->size);
	zassert_ok(script_fs_start("same_name"));
	wait_end();
	zassert_equal(last_record()->version, version);

	write_text(FOLDER "/same_name.lua", "print('changed')");
	zassert_ok(script_fs_start("same_name"));
	wait_end();
	zassert_not_equal(last_record()->version, version);
}

static void no_console(const char *text)
{
	ARG_UNUSED(text);
}

ZTEST(script_log, test_prompt)
{
	zassert_ok(script_repl_start(NULL, no_console));
	k_msleep(100);
	script_repl_input("\x04", 1); /* Ctrl+D */
	zassert_equal(wait_end(), SCRIPT_DONE);

	zassert_true(last_record()->prompt);
	zassert_equal(record.state, SCRIPT_LOG_DONE);
	zassert_str_equal(record.name, "repl");
	zassert_equal(record.version, 0);

	start_file("ok", "print('ok')");
	wait_end();
	zassert_false(last_record()->prompt);
}

/* A listener starts the next script before the listener of the record runs. */
ZTEST(script_log, test_next_script_from_a_listener)
{
	uint32_t number = script_log_last();

	write_text(FOLDER "/second.lua", "print('2')");
	chain = "second";
	start_file("first", "error('first')");
	zassert_equal(wait_end(), SCRIPT_FAILED);
	zassert_equal(wait_end(), SCRIPT_DONE);

	zassert_equal(read_record(number + 1)->state, SCRIPT_LOG_FAILED);
	zassert_str_equal(record.name, "first");
	zassert_equal(read_record(number + 2)->state, SCRIPT_LOG_DONE);
	zassert_str_equal(record.name, "second");
	zassert_str_equal(record.error, "");
}

ZTEST(script_log, test_long_name_and_long_error)
{
	static const struct script script = {
		.name = "a_name_that_is_much_too_long_for_a_record",
		.text = "error(string.rep('x', 200))",
		.size = 27,
	};

	zassert_ok(script_start(&script));
	wait_end();
	zassert_str_equal(last_record()->name, "a_name_that_is_much_too_long_...");
	zassert_equal(strlen(record.error), SCRIPT_LOG_ERROR_MAX);
	zassert_str_equal(&record.error[SCRIPT_LOG_ERROR_MAX - 4], "x...");
}

ZTEST(script_log, test_oldest_records_go_first)
{
	uint32_t number = script_log_last();
	uint32_t last;

	start_file("bad", "error('old')");
	wait_end();
	for (int i = 0; i < CONFIG_SCRIPT_LOG_RECORDS; i++) {
		start_file("ok", "print('ok')");
		wait_end();
	}
	last = number + 1 + CONFIG_SCRIPT_LOG_RECORDS;
	zassert_equal(script_log_last(), last);
	zassert_equal(script_log_read(number + 1, &record), -ENOENT);
	for (uint32_t i = number + 2; i <= last; i++) {
		/* The message of the oldest run is still in this slot. */
		zassert_str_equal(read_record(i)->error, "", "record %u", i);
	}
}

/* A new format of the file system removes the folder of the records. */
ZTEST(script_log, test_folder_removed)
{
	const struct flash_area *area;

	zassert_ok(flash_area_open(PARTITION_ID(scripts_partition), &area));
	zassert_ok(fs_unmount(MOUNT));
	zassert_ok(flash_area_flatten(area, 0, area->fa_size));
	zassert_ok(fs_mount(MOUNT));
	flash_area_close(area);
	zassert_ok(fs_mkdir(FOLDER));

	start_file("ok", "print('ok')");
	wait_end();
	zassert_equal(last_record()->state, SCRIPT_LOG_DONE);
}

ZTEST(script_log, test_restart)
{
	uint32_t number;
	uint32_t start;

	start_file("ok", "print('ok')");
	wait_end();
	number = script_log_last();
	start = last_record()->restart;

	restart();
	zassert_equal(script_log_last(), number);
	zassert_equal(read_record(number)->state, SCRIPT_LOG_DONE);
	zassert_equal(record.restart, start);

	/* The device restarts while a script runs. */
	start_file("loop", "while true do end");
	k_msleep(10);
	zassert_equal(last_record()->restart, start + 1);
	script_log_forget();
	zassert_equal(read_record(number + 1)->state, SCRIPT_LOG_NO_END);
	zassert_ok(script_abort());
	wait_end();
}

ZTEST(script_log, test_no_file_system)
{
	const struct script *script = script_find("same_name");

	zassert_ok(fs_unmount(MOUNT));
	script_log_forget();
	zassert_ok(script_start(script));
	zassert_equal(wait_end(), SCRIPT_DONE);
	zassert_equal(script_log_lost(), 1);
	zassert_equal(script_log_last(), 0);
	zassert_ok(fs_mount(MOUNT));
}

/* The record of the start is there, but the end cannot reach it. */
ZTEST(script_log, test_unmount_during_a_run)
{
	uint32_t lost = script_log_lost();

	start_file("loop", "while true do end");
	k_msleep(10);
	zassert_ok(fs_unmount(MOUNT));
	zassert_ok(script_abort());
	wait_end();
	k_msleep(10);
	zassert_equal(script_log_lost(), lost + 1);
	zassert_ok(fs_mount(MOUNT));
	zassert_equal(last_record()->state, SCRIPT_LOG_NO_END);
}

/* The number of the starts cannot be written, but the records still work. */
ZTEST(script_log, test_no_count_of_starts)
{
	static const char path[] = CONFIG_SCRIPT_LOG_PATH "/restarts";
	uint32_t number;

	start_file("ok", "print('ok')");
	wait_end();
	number = script_log_last();

	(void)fs_unlink(path); /* A new format removed it, maybe. */
	zassert_ok(fs_mkdir(path));
	script_log_forget();
	zassert_equal(script_log_last(), number);
	zassert_equal(script_log_lost(), 0);

	zassert_ok(script_fs_start("ok"));
	wait_end();
	zassert_equal(read_record(number + 1)->state, SCRIPT_LOG_DONE);
	zassert_ok(fs_unlink(path));
}

ZTEST(script_log, test_full_file_system)
{
	static uint8_t block[512];
	uint32_t number = script_log_last();
	uint32_t lost = script_log_lost();
	struct fs_file_t file;

	write_text(FOLDER "/ok.lua", "print('ok')");
	fs_file_t_init(&file);
	zassert_ok(fs_open(&file, FOLDER "/full", FS_O_CREATE | FS_O_WRITE));
	while (fs_write(&file, block, sizeof(block)) == sizeof(block)) {
	}
	(void)fs_close(&file);

	for (int i = 0; i < 2 * CONFIG_SCRIPT_LOG_RECORDS; i++) {
		zassert_ok(script_fs_start("ok"));
		zassert_equal(wait_end(), SCRIPT_DONE);
	}
	TC_PRINT("full file system: %u of %d records, %u writes failed\n",
		 script_log_last() - number, 2 * CONFIG_SCRIPT_LOG_RECORDS,
		 script_log_lost() - lost);
	zassert_true(script_log_last() - number == 2 * CONFIG_SCRIPT_LOG_RECORDS ||
		     script_log_lost() > lost);
}

ZTEST(script_log, test_flash_wear)
{
	const int runs = 100;

	write_text(FOLDER "/ok.lua", "print('ok')");
	write_text(FOLDER "/bad.lua", "error('the sensor failed')");
	flash_simulator_set_callbacks(flash, &callbacks);

	for (int i = 0; i < 2; i++) {
		writes = 0;
		erases = 0;
		for (int run = 0; run < runs; run++) {
			zassert_ok(script_fs_start(i == 0 ? "ok" : "bad"));
			wait_end();
		}
		TC_PRINT("%d runs %s: %d bytes written, %d blocks erased\n", runs,
			 i == 0 ? "done" : "failed", writes, erases);
		/* littlefs erases only to compact a folder. */
		zassert_true(erases < runs, "%d erases", erases);
	}
}

/* The power fails at each flash operation of a run, one after the other. */
ZTEST(script_log, test_power_failure)
{
	int cut;

	write_text(FOLDER "/ok.lua", "print('ok')");
	/* The values of this run need three files. */
	write_text(FOLDER "/bad.lua", "params = { s = ('x'):rep(150) }\n"
				      "function main() error('new') end");
	flash_simulator_set_callbacks(flash, &callbacks);

	for (cut = 0;; cut++) {
		uint32_t number;
		size_t size;

		zassert_ok(script_fs_start("ok"));
		wait_end();
		number = script_log_last();

		/* The next run also counts a start of the device, as after a boot. */
		script_log_forget();
		power_failed = false;
		power_left = cut;
		zassert_ok(script_fs_start("bad"));
		wait_end();
		power_left = -1;
		if (!power_failed) {
			break;
		}

		zassert_ok(fs_unmount(MOUNT));
		memcpy(flash_simulator_get_memory(flash, &size), image, sizeof(image));
		zassert_ok(fs_mount(MOUNT), "cut %d", cut);
		script_log_forget();

		zassert_equal(read_record(number)->state, SCRIPT_LOG_DONE, "cut %d", cut);
		zassert_str_equal(record.name, "ok");
		zassert_str_equal(record.error, "");
		if (script_log_last() == number) {
			continue;
		}
		zassert_equal(script_log_last(), number + 1, "cut %d", cut);
		zassert_str_equal(read_record(number + 1)->name, "bad", "cut %d", cut);
		/* The complete list or none: s="xxx...xxx" has 154 bytes. */
		zassert_true(strlen(record.params) == 0 || strlen(record.params) == 154,
			     "cut %d: %s", cut, record.params);
		if (record.state == SCRIPT_LOG_NO_END) {
			zassert_str_equal(record.error, "", "cut %d", cut);
		} else {
			zassert_equal(record.state, SCRIPT_LOG_FAILED, "cut %d", cut);
			zassert_not_null(strstr(record.error, "new"), "cut %d", cut);
		}
	}
	TC_PRINT("power failures at %d flash operations\n", cut);
	zassert_true(cut > 100, "%d", cut);
}

/* A record has the values of the parameters of a run. */
ZTEST(script_log, test_params)
{
	static const char text[] = "params = { n = 1, s = 'x', f = 0.5, b = true }\n"
				   "function main() end\n";
	const struct script_param values[] = {
		script_param_integer("n", -2),
		script_param_integer("f", 3),
		script_param_text("s", "a \"b\"\\\n\x01"),
	};
	static char text_value[241];
	struct script_param value;
	uint32_t number;

	write_text(FOLDER "/dose.lua", text);
	zassert_ok(script_fs_start("dose"));
	zassert_equal(wait_end(), SCRIPT_DONE);
	zassert_str_equal(last_record()->params, "b=true f=0.5 n=1 s=\"x\"", "%s", record.params);

	zassert_ok(script_fs_start_params("dose", values, ARRAY_SIZE(values), NULL));
	zassert_equal(wait_end(), SCRIPT_DONE);
	zassert_str_equal(last_record()->params, "b=true f=3.0 n=-2 s=\"a \\\"b\\\"\\\\\\n\\x01\"",
			  "%s", record.params);

	/* The record has all values that fit into one start, also in more than one file. */
	{
		static char expected[sizeof(text_value) + 32];
		const size_t lengths[] = {60 - 20 - 1, 100, 200};

		for (size_t i = 0; i < ARRAY_SIZE(lengths); i++) {
			memset(text_value, 'x', lengths[i]);
			text_value[lengths[i]] = '\0';
			value = script_param_text("s", text_value);
			snprintk(expected, sizeof(expected), "b=true f=0.5 n=1 s=\"%s\"",
				 text_value);
			zassert_ok(script_fs_start_params("dose", &value, 1, NULL));
			zassert_equal(wait_end(), SCRIPT_DONE);
			zassert_str_equal(last_record()->params, expected, "%s", record.params);
		}

		/* A list that is too long ends with "...", and never in a character. */
		for (size_t i = 0; i < 240; i += 2) {
			memcpy(&text_value[i], "\xc3\xa9", 2);
		}
		text_value[240] = '\0';
	}
	value = script_param_text("s", text_value);
	zassert_ok(script_fs_start_params("dose", &value, 1, NULL));
	zassert_equal(wait_end(), SCRIPT_DONE);
	number = script_log_last();
	/* "b=true f=0.5 n=1 s=\"" has 20 bytes, and 116 characters of 2 bytes follow. */
	zassert_equal(strlen(last_record()->params), 255, "%s", record.params);
	zassert_str_equal(&record.params[252], "...", "%s", record.params);
	zassert_equal((uint8_t)record.params[251], 0xa9, "%s", record.params);

	/* A wrong value: the error, and no values */
	value = script_param_integer("m", 1);
	zassert_ok(script_fs_start_params("dose", &value, 1, NULL));
	zassert_equal(wait_end(), SCRIPT_REFUSED);
	zassert_equal(last_record()->state, SCRIPT_LOG_REFUSED);
	zassert_str_equal(record.params, "");
#ifdef CONFIG_SHELL_BACKEND_DUMMY
	{
		const struct shell *sh = shell_backend_dummy_get_ptr();
		size_t size;

		shell_backend_dummy_clear_output(sh);
		zassert_ok(shell_execute_cmd(sh, "script log"));
		zassert_not_null(strstr(shell_backend_dummy_get_output(sh, &size),
					"  refused: dose: parameter m:"));
	}
#endif

	restart();
	zassert_not_equal(read_record(number)->params[0], '\0');

	/* A new record in the same slot has no old values. */
	for (int i = 0; i < CONFIG_SCRIPT_LOG_RECORDS; i++) {
		start_file("plain", "x = 1");
		zassert_equal(wait_end(), SCRIPT_DONE);
		zassert_str_equal(last_record()->params, "", "%s", record.params);
	}
}
