/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Scripts in the files of one folder */

#include <ctype.h>
#include <errno.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/printk.h>

#include <bridle/script/fs.h>

#include "script_backend.h"

#define EXTENSION_SIZE sizeof(CONFIG_SCRIPT_FS_EXTENSION)
#define PATH_SIZE      (sizeof(CONFIG_SCRIPT_FS_PATH "/") + SCRIPT_FS_NAME_MAX + EXTENSION_SIZE)

/*
 * The lock protects the buffer of the script and the entry. It also makes sure
 * that no file changes while the engine reads it.
 */
static K_MUTEX_DEFINE(lock);
static struct fs_dirent entry;

/*
 * The listeners get the report of a script after its end. Meanwhile the next
 * script can start. Two entries keep the name of the report correct. Only one
 * script runs, so one text is enough.
 */
static char text[CONFIG_SCRIPT_FS_MAX_SIZE] __aligned(4);
static char names[2][SCRIPT_FS_NAME_MAX + 1];
static struct script files[2] = {
	{.name = names[0], .text = text},
	{.name = names[1], .text = text},
};
/* The entry of the last start */
static int last;

bool script_fs_name_is_valid(const char *name)
{
	size_t length = strlen(name);

	if (length == 0 || length > SCRIPT_FS_NAME_MAX || name[0] == '.') {
		return false;
	}
	for (size_t i = 0; i < length; i++) {
		if (isalnum((unsigned char)name[i]) == 0 && strchr("_-.", name[i]) == NULL) {
			return false;
		}
	}

	return true;
}

static void script_path(char *path, const char *name)
{
	snprintk(path, PATH_SIZE, "%s/%s%s", CONFIG_SCRIPT_FS_PATH, name,
		 CONFIG_SCRIPT_FS_EXTENSION);
}

/* Check that a script file can be loaded. Call it with the lock. */
static int check_file(const char *path)
{
	int rc = fs_stat(path, &entry);

	if (rc != 0) {
		return rc;
	}
	if (entry.type != FS_DIR_ENTRY_FILE) {
		return -ENOENT;
	}
	if (entry.size == 0) {
		return -ENODATA;
	}

	return (entry.size > sizeof(text)) ? -EFBIG : 0;
}

bool script_fs_exists(const char *name)
{
	char path[PATH_SIZE];
	bool exists;

	if (!script_fs_name_is_valid(name)) {
		return false;
	}
	script_path(path, name);

	k_mutex_lock(&lock, K_FOREVER);
	exists = fs_stat(path, &entry) == 0 && entry.type == FS_DIR_ENTRY_FILE;
	k_mutex_unlock(&lock);

	return exists;
}

int script_fs_foreach(void (*function)(const char *name, void *user_data), void *user_data)
{
	const size_t extension = EXTENSION_SIZE - 1;
	char name[SCRIPT_FS_NAME_MAX + 1];
	struct fs_dir_t dir;
	int rc;

	fs_dir_t_init(&dir);

	k_mutex_lock(&lock, K_FOREVER);
	/* fs_opendir() writes an error message if there is no folder. */
	rc = fs_stat(CONFIG_SCRIPT_FS_PATH, &entry);
	if (rc == 0) {
		rc = fs_opendir(&dir, CONFIG_SCRIPT_FS_PATH);
	}
	while (rc == 0) {
		size_t length;

		rc = fs_readdir(&dir, &entry);
		if (rc != 0 || entry.name[0] == '\0') {
			break;
		}

		length = strlen(entry.name);
		if (entry.type != FS_DIR_ENTRY_FILE || length <= extension ||
		    length - extension > SCRIPT_FS_NAME_MAX ||
		    strcmp(&entry.name[length - extension], CONFIG_SCRIPT_FS_EXTENSION) != 0) {
			continue;
		}
		memcpy(name, entry.name, length - extension);
		name[length - extension] = '\0';
		if (script_fs_name_is_valid(name)) {
			function(name, user_data);
		}
	}
	(void)fs_closedir(&dir);
	k_mutex_unlock(&lock);

	return (rc == -ENOENT) ? 0 : rc;
}

/* Read the file into the buffer. Call it with the lock and after check_file(). */
static int read_file(const char *path, size_t *length)
{
	struct fs_file_t file;
	size_t size;
	size_t done = 0;
	int rc;

	size = entry.size;

	fs_file_t_init(&file);
	rc = fs_open(&file, path, FS_O_READ);
	if (rc != 0) {
		return rc;
	}
	while (done < size) {
		ssize_t count = fs_read(&file, &text[done], size - done);

		if (count <= 0) {
			rc = (count < 0) ? (int)count : -EIO;
			break;
		}
		done += count;
	}
	(void)fs_close(&file);

	*length = size;

	return rc;
}

int script_fs_start_params(const char *name, const struct script_param *params, size_t count,
			   uint32_t *number)
{
	char path[PATH_SIZE];
	int rc;

	rc = script_params_check(params, count);
	if (rc != 0) {
		return rc;
	}
	if (!script_fs_name_is_valid(name)) {
		return -ENOENT;
	}
	script_path(path, name);

	k_mutex_lock(&lock, K_FOREVER);
	rc = check_file(path);
	if (rc == 0 && script_running() != NULL) {
		/* The buffer can be in use. */
		rc = -EBUSY;
	}
	if (rc == 0) {
		int next = 1 - last;

		rc = read_file(path, &files[next].size);
		if (rc == 0) {
			strcpy(names[next], name);
			rc = script_start_params(&files[next], params, count, number);
		}
		if (rc == 0) {
			last = next;
		}
	}
	k_mutex_unlock(&lock);

	return rc;
}

int script_fs_start(const char *name)
{
	return script_fs_start_params(name, NULL, 0, NULL);
}

int script_fs_version(const char *name, uint32_t *size, uint32_t *version)
{
	/* The buffer of the script can be in use. The lock protects this one too. */
	static uint8_t part[64];
	char path[PATH_SIZE];
	struct fs_file_t file;
	uint32_t crc = 0;
	ssize_t count;
	int rc;

	if (!script_fs_name_is_valid(name)) {
		return -ENOENT;
	}
	script_path(path, name);
	fs_file_t_init(&file);

	k_mutex_lock(&lock, K_FOREVER);
	rc = check_file(path);
	if (rc == 0) {
		*size = entry.size;
		rc = fs_open(&file, path, FS_O_READ);
	}
	if (rc == 0) {
		while ((count = fs_read(&file, part, sizeof(part))) > 0) {
			crc = crc32_ieee_update(crc, part, count);
		}
		rc = (int)count;
		(void)fs_close(&file);
	}
	if (rc == 0) {
		*version = crc;
	}
	k_mutex_unlock(&lock);

	return rc;
}

int script_fs_install(const char *path, const char *name)
{
	char target[PATH_SIZE];
	int rc;

	if (!script_fs_name_is_valid(name)) {
		return -EINVAL;
	}
	script_path(target, name);

	k_mutex_lock(&lock, K_FOREVER);
	rc = check_file(path);
	if (rc == 0 && fs_stat(CONFIG_SCRIPT_FS_PATH, &entry) == -ENOENT) {
		rc = fs_mkdir(CONFIG_SCRIPT_FS_PATH);
	}
	if (rc == 0) {
		rc = fs_rename(path, target);
	}
	k_mutex_unlock(&lock);

	return rc;
}

int script_fs_remove(const char *name)
{
	char path[PATH_SIZE];
	int rc;

	if (!script_fs_name_is_valid(name)) {
		return -ENOENT;
	}
	script_path(path, name);

	k_mutex_lock(&lock, K_FOREVER);
	/* fs_unlink() writes an error message if there is no file. */
	rc = fs_stat(path, &entry);
	if (rc == 0 && entry.type != FS_DIR_ENTRY_FILE) {
		rc = -ENOENT;
	}
	if (rc == 0) {
		rc = fs_unlink(path);
	}
	k_mutex_unlock(&lock);

	return rc;
}

bool script_fs_is_file(const struct script *script)
{
	return script == &files[0] || script == &files[1];
}
