/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The record of each run, in the files of one folder.
 *
 * The record of the run n is in the slot n % CONFIG_SCRIPT_LOG_RECORDS. So a new
 * record replaces the oldest one. A slot has a file for the run, after an error
 * a file for the message, and with parameters one or more files for their values.
 * All have at most 64 bytes: littlefs keeps such a file with the data of the
 * folder, and it needs no block of its own, if its cache has 64 bytes or more.
 *
 * The listener of the engine writes in the thread of the engine: before the
 * script runs, and after its end. So a record is there also if the device
 * restarts during the run, and no other run can come in between. littlefs
 * replaces the content of a file in one step, when the file is closed.
 */

#include <errno.h>
#include <string.h>
#include <time.h>

#include <zephyr/fs/fs.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/clock.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/printk.h>

#include <bridle/script/log.h>

#include "script_backend.h"
#include "script_log.h"

LOG_MODULE_REGISTER(script_log, CONFIG_SCRIPT_LOG_LOG_LEVEL);

#define FORMAT    1
/* In the state of a run file: the run was a prompt */
#define PROMPT    0x80
#define PATH_SIZE (sizeof(CONFIG_SCRIPT_LOG_PATH) + 16)
/* A date before the year 2001 comes from a clock that nobody set. */
#define DATE_MIN  978307200

/* The file of a run. The name follows without an end. */
struct run_file {
	uint8_t format;
	uint8_t state;
	uint8_t name_length;
	/* Length of the message in the file of the error, or 0 without a message */
	uint8_t error_length;
	uint32_t number;
	uint32_t restart;
	uint32_t duration_ms;
	uint32_t version;
	uint32_t date;
	uint64_t start_ms;
	char name[SCRIPT_LOG_NAME_MAX];
};

/* The file of the error message of a run */
struct error_file {
	uint32_t number;
	char text[SCRIPT_LOG_ERROR_MAX];
};

/*
 * A part of the values of a run. A file of up to 64 bytes needs no block of its own, so
 * a long text is in more than one file.
 */
struct params_file {
	uint32_t number;
	char text[60];
};

BUILD_ASSERT(sizeof(struct run_file) <= 64 && sizeof(struct error_file) <= 64 &&
	     sizeof(struct params_file) <= 64);

/* The lock protects all variables and the files. */
static K_MUTEX_DEFINE(lock);
static bool loaded;
static uint32_t last;
static uint32_t restart;
static uint32_t lost;
/* The run that the engine runs now, or 0 */
static uint32_t current;
/* The buffers are not on the stack, because the stack of a shell is small. */
static struct run_file run;
static struct error_file message;
static struct params_file values;
static struct fs_dirent entry;
static struct fs_file_t file;

static void slot_path(char *path, uint32_t number, const char *suffix)
{
	snprintk(path, PATH_SIZE, "%s/%u%s", CONFIG_SCRIPT_LOG_PATH,
		 number % CONFIG_SCRIPT_LOG_RECORDS, suffix);
}

static int write_file(const char *path, const void *data, size_t size)
{
	ssize_t count;
	int close_rc;
	int rc;

	fs_file_t_init(&file);
	rc = fs_open(&file, path, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);
	if (rc != 0) {
		return rc;
	}
	count = fs_write(&file, data, size);
	close_rc = fs_close(&file);
	if (count != (ssize_t)size) {
		return (count < 0) ? (int)count : -ENOSPC;
	}

	return close_rc;
}

/* Read a file of at most size bytes. Return the number of bytes. */
static int read_file(const char *path, void *data, size_t size)
{
	ssize_t count;
	int rc;

	/* fs_open() writes an error message if there is no file. */
	rc = fs_stat(path, &entry);
	if (rc != 0) {
		return rc;
	}
	fs_file_t_init(&file);
	rc = fs_open(&file, path, FS_O_READ);
	if (rc != 0) {
		return rc;
	}
	count = fs_read(&file, data, size);
	(void)fs_close(&file);

	return (int)count;
}

/* Read the file of the slot of a number into the variable run. */
static bool read_run(uint32_t number)
{
	char path[PATH_SIZE];
	int count;

	slot_path(path, number, "");
	count = read_file(path, &run, sizeof(run));

	return count >= (int)offsetof(struct run_file, name) && run.format == FORMAT &&
	       run.name_length <= SCRIPT_LOG_NAME_MAX &&
	       count == (int)(offsetof(struct run_file, name) + run.name_length) &&
	       run.number % CONFIG_SCRIPT_LOG_RECORDS == number % CONFIG_SCRIPT_LOG_RECORDS;
}

static void warn(int rc)
{
	lost++;
	LOG_WRN("cannot write a record (error %d)", rc);
}

/*
 * Find the last record and count this start of the device. The file system can
 * be mounted late, so each user of the files calls this function first.
 */
static int load(void)
{
	static const char name[] = CONFIG_SCRIPT_LOG_PATH "/restarts";
	uint32_t count = 0;
	int rc;
	int count_rc;

	/* Also later, because the folder can go, for example with a new format. */
	rc = fs_stat(CONFIG_SCRIPT_LOG_PATH, &entry);
	if (rc == -ENOENT) {
		rc = fs_mkdir(CONFIG_SCRIPT_LOG_PATH);
	}
	if (rc != 0 || loaded) {
		return rc;
	}

	if (read_file(name, &count, sizeof(count)) != sizeof(count)) {
		count = 0;
	}
	restart = count + 1;
	/* The old records stay visible, also on a read-only file system. */
	count_rc = write_file(name, &restart, sizeof(restart));

	last = 0;
	for (uint32_t slot = 0; slot < CONFIG_SCRIPT_LOG_RECORDS; slot++) {
		if (read_run(slot) && run.number > last) {
			last = run.number;
		}
	}
	loaded = true;
	if (count_rc != 0) {
		LOG_WRN("cannot count the start of the device (error %d)", count_rc);
	}

	return 0;
}

/* Copy a text. A text that is too long ends with "...". */
static size_t cut(char *to, size_t size, const char *from)
{
	size_t length = strlen(from);

	if (length > size) {
		memcpy(to, from, size - 3);
		memcpy(&to[size - 3], "...", 3);
		return size;
	}
	memcpy(to, from, length);

	return length;
}

/* Write the variable run into its slot. */
static int write_run(void)
{
	char path[PATH_SIZE];

	slot_path(path, run.number, "");

	return write_file(path, &run, offsetof(struct run_file, name) + run.name_length);
}

#ifdef CONFIG_SCRIPT_PARAMS
#define PARAMS_PART  sizeof(values.text)
#define PARAMS_PARTS DIV_ROUND_UP(SCRIPT_LOG_PARAMS_MAX, PARAMS_PART)

/* The files are "p", "p1", "p2" and so on. */
static void part_path(char *path, uint32_t number, size_t part)
{
	char suffix[8] = "p";

	if (part > 0) {
		snprintk(suffix, sizeof(suffix), "p%u", (unsigned int)part);
	}
	slot_path(path, number, suffix);
}

/* The number of the run is in each file, so the files of an old run do no harm. */
static void read_values(uint32_t number, char *text)
{
	char path[PATH_SIZE];
	size_t used = 0;

	for (size_t part = 0; part < PARAMS_PARTS; part++) {
		int size;

		/* fs_open() writes an error message if there is no file. */
		part_path(path, number, part);
		if (fs_stat(path, &entry) != 0) {
			break;
		}
		size = read_file(path, &values, sizeof(values)) -
		       (int)offsetof(struct params_file, text);
		if (size <= 0 || values.number != number) {
			break;
		}
		memcpy(&text[used], values.text, MIN((size_t)size, SCRIPT_LOG_PARAMS_MAX - used));
		used += MIN((size_t)size, SCRIPT_LOG_PARAMS_MAX - used);
		if (size < (int)PARAMS_PART) {
			break;
		}
	}
}
#endif

/*
 * The values of an old run must not stay in the slot. The first part is enough: the
 * other parts have the number of their run, and nobody reads them without the first
 * one. Each file that the engine looks for delays the start of the script.
 */
static void remove_values(uint32_t number)
{
	char path[PATH_SIZE];

	slot_path(path, number, "p");
	/* fs_unlink() writes an error message if there is no file. */
	if (IS_ENABLED(CONFIG_SCRIPT_PARAMS) && fs_stat(path, &entry) == 0) {
		(void)fs_unlink(path);
	}
}

static void started(const struct script *script)
{
	uint64_t now = k_uptime_get();
	struct timespec date = {0};
	uint32_t version = crc32_ieee((const uint8_t *)script->text, script->size);
	int rc;

	(void)sys_clock_gettime(SYS_CLOCK_REALTIME, &date);

	k_mutex_lock(&lock, K_FOREVER);
	current = 0;
	rc = load();
	if (rc == 0) {
		memset(&run, 0, sizeof(run));
		run.format = FORMAT;
		run.state = SCRIPT_LOG_RUNNING;
		run.number = last + 1;
		run.restart = restart;
		run.start_ms = now;
		run.date = (date.tv_sec >= DATE_MIN) ? (uint32_t)date.tv_sec : 0;
		run.version = version;
		run.name_length = cut(run.name, sizeof(run.name), script->name);
		rc = write_run();
	}
	if (rc == 0) {
		remove_values(run.number);
	}
	if (rc == 0) {
		last = run.number;
		current = run.number;
	} else {
		warn(rc);
	}
	k_mutex_unlock(&lock);
}

static void ended(const struct script_report *report)
{
	char path[PATH_SIZE];
	int rc = 0;

	k_mutex_lock(&lock, K_FOREVER);
	/* Without a record of the start, there is nothing to complete. */
	if (current != 0 && (!read_run(current) || run.number != current)) {
		/* For example after an unmount or a format during the run */
		warn(-ENOENT);
	} else if (current != 0) {
		/* The one result with another number in the record. */
		run.state = (report->result == SCRIPT_REFUSED ? SCRIPT_LOG_REFUSED
							      : (uint8_t)report->result) |
			    (report->prompt ? PROMPT : 0);
		run.duration_ms = report->duration_ms;

		/* First the message. The file of the run says that the run ended. */
		if (report->message[0] != '\0') {
			size_t length;

			message.number = current;
			length = cut(message.text, sizeof(message.text), report->message);
			run.error_length = (uint8_t)length;
			slot_path(path, current, "e");
			rc = write_file(path, &message, offsetof(struct error_file, text) + length);
		}
		if (rc == 0) {
			rc = write_run();
		}
		if (rc != 0) {
			warn(rc);
		}
	}
	current = 0;
	k_mutex_unlock(&lock);
}

SCRIPT_LISTENER_RUN_DEFINE(script_log, started, ended);

#ifdef CONFIG_SCRIPT_PARAMS
static void params(const struct script *script, const struct script_param *list, size_t count)
{
	/* The buffer is not on the stack, as the others. */
	static char line[SCRIPT_LOG_PARAMS_MAX + 1];
	char path[PATH_SIZE];
	size_t length;
	int rc;

	ARG_UNUSED(script);

	k_mutex_lock(&lock, K_FOREVER);
	if (current != 0) {
		script_params_format(list, count, line, sizeof(line));
		length = strlen(line);
		/* The first part last: with it, all parts are there, also after a loss of power. */
		rc = 0;
		for (size_t part = DIV_ROUND_UP(length, PARAMS_PART); part-- > 0 && rc == 0;) {
			size_t size = MIN(length - part * PARAMS_PART, PARAMS_PART);

			values.number = current;
			memcpy(values.text, &line[part * PARAMS_PART], size);
			part_path(path, current, part);
			rc = write_file(path, &values, offsetof(struct params_file, text) + size);
		}
		if (rc != 0) {
			warn(rc);
		}
	}
	k_mutex_unlock(&lock);
}

SCRIPT_LISTENER_PARAMS_DEFINE(script_log_params, params);
#endif

uint32_t script_log_current(void)
{
	uint32_t number;

	k_mutex_lock(&lock, K_FOREVER);
	number = current;
	k_mutex_unlock(&lock);

	return number;
}

uint32_t script_log_last(void)
{
	uint32_t number;

	k_mutex_lock(&lock, K_FOREVER);
	number = (load() == 0) ? last : 0;
	k_mutex_unlock(&lock);

	return number;
}

int script_log_read(uint32_t number, struct script_log_record *record)
{
	char path[PATH_SIZE];
	int rc = -ENOENT;

	k_mutex_lock(&lock, K_FOREVER);
	if (load() == 0 && number > 0 && read_run(number) && run.number == number) {
		*record = (struct script_log_record){
			.number = run.number,
			.restart = run.restart,
			.start_ms = run.start_ms,
			.date = run.date,
			.duration_ms = run.duration_ms,
			.version = run.version,
			.state = run.state & ~PROMPT,
			.prompt = (run.state & PROMPT) != 0,
		};
		memcpy(record->name, run.name, run.name_length);
		if (run.state == SCRIPT_LOG_RUNNING && number != current) {
			record->state = SCRIPT_LOG_NO_END;
		}

		/* Without this length, a message of an older run can be there. */
		if (run.error_length > 0 && run.error_length <= SCRIPT_LOG_ERROR_MAX) {
			slot_path(path, number, "e");
			if (read_file(path, &message, sizeof(message)) ==
				    (int)(offsetof(struct error_file, text) + run.error_length) &&
			    message.number == number) {
				memcpy(record->error, message.text, run.error_length);
			}
		}
#ifdef CONFIG_SCRIPT_PARAMS
		read_values(number, record->params);
#endif
		rc = 0;
	}
	k_mutex_unlock(&lock);

	return rc;
}

uint32_t script_log_lost(void)
{
	return lost;
}

#ifdef CONFIG_ZTEST
void script_log_forget(void)
{
	k_mutex_lock(&lock, K_FOREVER);
	loaded = false;
	current = 0;
	lost = 0;
	k_mutex_unlock(&lock);
}
#endif

/* Count the start of the device now, also if no script runs. */
static int count_start(void)
{
	(void)script_log_last();

	return 0;
}

SYS_INIT(count_start, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
