/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The language with a storage. "A restart" here means: Reins forgets the value in RAM and
 * loads the settings again.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/settings/settings.h>
#include <zephyr/ztest.h>
#include <zephyr/zbus/zbus.h>

#include "common.h"
#include "reins_internal.h"
#include "storage.h"

/* Long enough for a change to be saved */
#define SAVE_TIME K_MSEC(CONFIG_REINS_SETTINGS_SAVE_DELAY + 50)

/* What the start of Reins has done, before any test has changed something */
static struct {
	struct messages messages;
	char language_in_open[sizeof(language_in_open)];
	int others_loaded;
} boot;

static void *setup(void)
{
	sync_ui();
	boot.messages = messages;
	strcpy(boot.language_in_open, language_in_open);
	boot.others_loaded = storage_others_loaded();

	return NULL;
}

/* A state without a saved value, and without anything that still waits */
static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	storage_fail(false);
	k_sleep(SAVE_TIME);
	sync_ui();
	storage_reset();
	reins_settings_forget();
	memset(&messages, 0, sizeof(messages));
}

static void restart(void)
{
	reins_settings_forget();
	zassert_ok(settings_load_subtree("reins"));
	sync_ui();
}

static const char *current(void)
{
	return reins_language_get()->code;
}

/**
 * @brief The saved language applies before the first page opens, and before the init of an app
 *
 * The storage holds "de" at boot. Reins loads its own settings only.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_loaded_at_start)
{
	zassert_str_equal(boot.language_in_open, "de");
	zassert_str_equal(language_in_init, "de");
	zassert_equal(boot.messages.count, 1);
	zassert_str_equal(boot.messages.last, "de");
	zassert_equal(boot.others_loaded, 0);
}

/**
 * @brief A change applies at once, is announced on the UI thread, and is saved later
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_set_and_load)
{
	zassert_str_equal(current(), "en");

	zassert_ok(reins_language_set("de"));
	zassert_str_equal(current(), "de");
	zassert_equal(storage_writes(), 0, "The caller has written");
	sync_ui();
	zassert_equal(messages.count, 1);
	zassert_str_equal(messages.last, "de");
	zassert_str_equal(messages.thread, "reins_dummy");
	k_msleep(CONFIG_REINS_SETTINGS_SAVE_DELAY / 2);
	zassert_equal(storage_writes(), 0, "Saved without a delay");

	k_sleep(SAVE_TIME);
	zassert_equal(storage_writes(), 1);
	zassert_true(storage_has("de"));

	restart();
	zassert_str_equal(current(), "de");
}

/**
 * @brief Fast changes are saved as one, with the last value
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_fast_changes)
{
	zassert_ok(reins_language_set("de"));
	k_msleep(CONFIG_REINS_SETTINGS_SAVE_DELAY / 4);
	zassert_ok(reins_language_set("en"));
	k_msleep(CONFIG_REINS_SETTINGS_SAVE_DELAY / 4);
	zassert_ok(reins_language_set("pt_BR"));
	k_sleep(SAVE_TIME);
	sync_ui();

	zassert_equal(storage_writes(), 1);
	zassert_true(storage_has("pt_BR"));
	zassert_str_equal(messages.last, "pt_BR");
}

/**
 * @brief A preview shows a language, but does not choose it
 *
 * Neither the preview nor its end writes anything. A choice that waits to be saved is still saved,
 * and not the language of the preview.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_preview)
{
	zassert_ok(reins_settings_preview("de"));
	zassert_str_equal(current(), "de");
	sync_ui();
	zassert_str_equal(messages.last, "de");
	zassert_ok(reins_settings_preview(NULL));
	zassert_str_equal(current(), "en");
	k_sleep(SAVE_TIME);
	zassert_equal(storage_writes(), 0);

	zassert_ok(reins_language_set("pt_BR"));
	zassert_ok(reins_settings_preview("de"));
	k_sleep(SAVE_TIME);
	zassert_equal(storage_writes(), 1);
	zassert_true(storage_has("pt_BR"));
	zassert_ok(reins_settings_preview(NULL));
	zassert_str_equal(current(), "pt_BR");
	sync_ui();
}

/**
 * @brief The same value again gives no message and no write
 *
 * The first choice of the default language is saved, so that it stays if a later firmware has
 * another default.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_same_value)
{
	zassert_ok(reins_language_set("en"));
	k_sleep(SAVE_TIME);
	sync_ui();
	zassert_equal(messages.count, 0);
	zassert_equal(storage_writes(), 1);
	zassert_true(storage_has("en"));

	zassert_ok(reins_language_set("en"));
	k_sleep(SAVE_TIME);
	sync_ui();
	zassert_equal(messages.count, 0);
	zassert_equal(storage_writes(), 1);
}

/**
 * @brief A language that the image does not have changes nothing
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_unknown_code)
{
	zassert_equal(reins_language_set("fr"), -ENOENT);
	zassert_equal(reins_language_set(""), -ENOENT);
	zassert_equal(reins_language_set(NULL), -EINVAL);
	k_sleep(SAVE_TIME);
	sync_ui();

	zassert_str_equal(current(), "en");
	zassert_equal(messages.count, 0);
	zassert_equal(storage_writes(), 0);
}

/**
 * @brief A damaged, too long or unknown value gives the default, and stays in the storage
 *
 * A later firmware may know the value. Only a choice of the user replaces it.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_bad_value)
{
	static const struct {
		const char *value;
		size_t len;
	} values[] = {
		{"fr", 2},
		{"de\0x", 4},
		{"de", 3},
		{"\xff\x01", 2},
		{"a_language_code_that_is_too_long", 32},
	};

	ARRAY_FOR_EACH_PTR(values, bad) {
		storage_reset();
		storage_set(bad->value, bad->len);
		restart();
		zassert_str_equal(current(), "en", "Value %zu", ARRAY_INDEX(values, bad));

		zassert_ok(settings_save_subtree("reins"));
		k_sleep(SAVE_TIME);
		zassert_equal(storage_writes(), 0, "Value %zu", ARRAY_INDEX(values, bad));
		zassert_true(storage_holds(bad->value, bad->len), "Value %zu",
			     ARRAY_INDEX(values, bad));
	}
	zassert_equal(messages.count, 0);

	zassert_ok(reins_language_set("en"));
	k_sleep(SAVE_TIME);
	zassert_true(storage_has("en"));
}

/**
 * @brief A failed write is tried again a few times, not forever
 *
 * After that, the next call of reins_language_set() tries again, also with the same value.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_failed_write)
{
	storage_fail(true);
	zassert_ok(reins_language_set("de"));
	k_sleep(K_MSEC(10 * CONFIG_REINS_SETTINGS_SAVE_DELAY));
	zassert_equal(storage_writes(), 4);
	zassert_str_equal(current(), "de");

	/* The old value of the storage does not come back. */
	storage_set("en", 2);
	zassert_ok(settings_load_subtree("reins"));
	zassert_str_equal(current(), "de");

	storage_fail(false);
	zassert_ok(reins_language_set("de"));
	k_sleep(SAVE_TIME);
	zassert_equal(storage_writes(), 5);
	zassert_true(storage_has("de"));
}

/**
 * @brief A late settings_load() of the product does not replace a value that is not saved yet
 *
 * A value that is saved, it replaces with the one in the storage.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_late_load)
{
	storage_set("en", 2);
	zassert_ok(reins_language_set("de"));
	zassert_ok(settings_load());
	zassert_str_equal(current(), "de");
	k_sleep(SAVE_TIME);
	zassert_true(storage_has("de"));

	storage_set("pt_BR", 5);
	zassert_ok(settings_load());
	sync_ui();
	zassert_str_equal(current(), "pt_BR");
	zassert_str_equal(messages.last, "pt_BR");
}

/**
 * @brief settings_save_subtree() saves at once, for example before a restart
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_save_now)
{
	zassert_ok(reins_language_set("de"));
	zassert_ok(settings_save_subtree("reins"));
	zassert_true(storage_has("de"));
}

/**
 * @brief A change while the storage is written is saved after it
 *
 * The caller does not wait for the write.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_change_during_write)
{
	storage_block();
	zassert_ok(reins_language_set("de"));
	zassert_true(WAIT_FOR(storage_is_blocked(), USEC_PER_SEC, k_msleep(1)));

	zassert_ok(reins_language_set("pt_BR"));
	zassert_str_equal(current(), "pt_BR");
	sync_ui();
	zassert_str_equal(messages.last, "pt_BR", "The UI thread waits for the storage");
	zassert_true(storage_is_blocked());

	storage_release();
	k_sleep(SAVE_TIME);
	zassert_equal(storage_writes(), 2);
	zassert_true(storage_has("pt_BR"));
}

/**
 * @brief A message is not lost if somebody else holds the channel
 *
 * The UI thread does not wait for the channel.
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_busy_channel)
{
	zassert_ok(zbus_chan_claim(&reins_language_chan, K_NO_WAIT));
	zassert_ok(reins_language_set("de"));
	k_msleep(20);
	zassert_equal(messages.count, 0);
	zassert_ok(zbus_chan_finish(&reins_language_chan));

	k_msleep(20);
	zassert_equal(messages.count, 1);
	zassert_str_equal(messages.last, "de");
}

#define THREADS 3
#define ROUNDS  50

static K_THREAD_STACK_ARRAY_DEFINE(stacks, THREADS, 1024 + CONFIG_TEST_EXTRA_STACK_SIZE);
static struct k_thread threads[THREADS];

static void set_often(void *code, void *unused1, void *unused2)
{
	ARG_UNUSED(unused1);
	ARG_UNUSED(unused2);

	for (int i = 0; i < ROUNDS; i++) {
		(void)reins_language_set(code);
		(void)reins_language_set("en");
		(void)reins_language_set(code);
		k_msleep(3);
	}
}

/**
 * @brief Several threads change the language, at the end RAM, channel and storage agree
 *
 * @ingroup bridle_reins_settings_tests
 */
ZTEST(reins_saved, test_several_threads)
{
	static const char *const codes[THREADS] = {"de", "pt_BR", "en"};
	const char *last;

	for (int i = 0; i < THREADS; i++) {
		(void)k_thread_create(&threads[i], stacks[i], K_THREAD_STACK_SIZEOF(stacks[i]),
				      set_often, (void *)codes[i], NULL, NULL,
				      K_PRIO_PREEMPT(1 + i), 0, K_NO_WAIT);
	}
	for (int i = 0; i < THREADS; i++) {
		zassert_ok(k_thread_join(&threads[i], K_SECONDS(5)));
	}
	k_sleep(SAVE_TIME);
	sync_ui();

	last = current();
	zassert_str_equal(messages.last, last);
	zassert_true(storage_has(last));
}

ZTEST_SUITE(reins_saved, NULL, setup, before, NULL, NULL);
