/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * A storage back-end for the settings. Before the start of Reins, it holds the language "de",
 * as if it had been saved before the restart.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>

#include "storage.h"

#define LANGUAGE "reins/language"

static char language[64] = "de";
static size_t language_len = 2;
static int writes;
static bool failing;
static bool block_next;
static bool blocked;
static int others_loaded;

static K_SEM_DEFINE(release, 0, 1);

static ssize_t read_value(void *cb_arg, void *data, size_t len)
{
	size_t size = MIN(len, language_len);

	memcpy(data, cb_arg, size);

	return size;
}

static int load(struct settings_store *cs, const struct settings_load_arg *arg)
{
	ARG_UNUSED(cs);

	if (language_len > 0) {
		(void)settings_call_set_handler(LANGUAGE, language_len, read_value, language, arg);
	}
	/* Its value does not matter, only whether somebody asks for it. */
	(void)settings_call_set_handler("other/value", 1, read_value, language, arg);

	return 0;
}

static int save(struct settings_store *cs, const char *name, const char *value, size_t len)
{
	ARG_UNUSED(cs);

	if (strcmp(name, LANGUAGE) != 0 || len > sizeof(language)) {
		return -EINVAL;
	}

	writes++;
	if (block_next) {
		block_next = false;
		blocked = true;
		(void)k_sem_take(&release, K_SECONDS(5));
		blocked = false;
	}
	if (failing) {
		return -EIO;
	}
	storage_set(value, len);

	return 0;
}

static const struct settings_store_itf storage_itf = {
	.csi_load = load,
	.csi_save = save,
};

static struct settings_store storage = {.cs_itf = &storage_itf};

/* For CONFIG_SETTINGS_CUSTOM, settings_subsys_init() calls this. */
int settings_backend_init(void)
{
	settings_src_register(&storage);
	settings_dst_register(&storage);

	return 0;
}

static int other_set(const char *key, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	ARG_UNUSED(key);
	ARG_UNUSED(len);
	ARG_UNUSED(read_cb);
	ARG_UNUSED(cb_arg);

	others_loaded++;

	return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(other, "other", NULL, other_set, NULL, NULL);

void storage_set(const char *value, size_t len)
{
	memcpy(language, value, len);
	language_len = len;
}

bool storage_holds(const char *value, size_t len)
{
	return language_len == len && memcmp(language, value, len) == 0;
}

bool storage_has(const char *value)
{
	return storage_holds(value, strlen(value));
}

int storage_writes(void)
{
	return writes;
}

void storage_fail(bool fail)
{
	failing = fail;
}

void storage_block(void)
{
	k_sem_reset(&release);
	block_next = true;
}

void storage_release(void)
{
	k_sem_give(&release);
}

bool storage_is_blocked(void)
{
	return blocked;
}

void storage_reset(void)
{
	language_len = 0;
	writes = 0;
	failing = false;
	block_next = false;
}

int storage_others_loaded(void)
{
	return others_loaded;
}
