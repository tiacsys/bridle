/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include "common.h"

char output[256];
char message[128];
char ended[64];
const char *chain;
static enum script_result result;
static K_SEM_DEFINE(end, 0, 1);

static void on_output(const struct script *script, const char *line)
{
	size_t used = strlen(output);

	ARG_UNUSED(script);

	snprintf(&output[used], sizeof(output) - used, "%s\n", line);
}

static void on_end(const struct script_report *report)
{
	size_t used = strlen(ended);

	snprintf(&ended[used], sizeof(ended) - used, "%s ", report->script->name);
	result = report->result;
	snprintf(message, sizeof(message), "%s", report->message);
	k_sem_give(&end);
}

SCRIPT_LISTENER_DEFINE(test_listener, on_output, on_end);

/* This listener runs before test_listener, because of its name. */
static void start_chain(const struct script_report *report)
{
	const char *next = chain;

	ARG_UNUSED(report);

	chain = NULL;
	if (next != NULL) {
		(void)script_fs_start(next);
	}
}

SCRIPT_LISTENER_DEFINE(test_chain, NULL, start_chain);

enum script_result wait_end(void)
{
	zassert_ok(k_sem_take(&end, K_SECONDS(5)), "the script did not end");

	return result;
}

const char *run_file(const char *name)
{
	output[0] = '\0';
	zassert_ok(script_fs_start(name), "cannot start %s", name);
	zassert_equal(wait_end(), SCRIPT_DONE, "%s", message);

	return output;
}

void write_file(const char *path, const char *text, size_t size)
{
	struct fs_file_t file;

	fs_file_t_init(&file);
	zassert_ok(fs_open(&file, path, FS_O_CREATE | FS_O_WRITE));
	zassert_ok(fs_truncate(&file, 0));
	zassert_equal(fs_write(&file, text, size), (ssize_t)size);
	zassert_ok(fs_close(&file));
}

void write_text(const char *path, const char *text)
{
	write_file(path, text, strlen(text));
}

int read_text(const char *path, char *text, size_t size)
{
	struct fs_file_t file;
	ssize_t count;
	int rc;

	fs_file_t_init(&file);
	rc = fs_open(&file, path, FS_O_READ);
	if (rc != 0) {
		return rc;
	}
	count = fs_read(&file, text, size);
	zassert_ok(fs_close(&file));

	return count;
}

void clean(void)
{
	static struct fs_dirent entry;
	char path[sizeof(FOLDER) + sizeof(entry.name)];
	struct fs_dir_t dir;

	script_abort();
	while (script_running() != NULL) {
		k_msleep(1);
	}
	k_sem_reset(&end);
	chain = NULL;
	ended[0] = '\0';

	if (fs_stat(FOLDER, &entry) != 0) {
		zassert_ok(fs_mkdir(FOLDER));
		return;
	}
	while (true) {
		fs_dir_t_init(&dir);
		zassert_ok(fs_opendir(&dir, FOLDER));
		zassert_ok(fs_readdir(&dir, &entry));
		zassert_ok(fs_closedir(&dir));
		if (entry.name[0] == '\0') {
			break;
		}
		snprintf(path, sizeof(path), "%s/%s", FOLDER, entry.name);
		zassert_ok(fs_unlink(path));
	}
}
