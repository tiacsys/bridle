/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The settings of Reins, for now only the language.
 *
 * Three places change what the user sees: reins_language_set() in any thread, the settings
 * subsystem when it loads, and reins_settings_preview(). The last one is for the shell commands. It
 * shows another language for a moment, on top of the value and without saving it. All only take the
 * spinlock, so they never wait, also not with the lock of the settings that is held while loading.
 *
 * What takes long happens elsewhere:
 * - The UI thread first lets the core show the new texts, and then publishes the channel. It
 *   takes the value that is current then, so the last message is always right, also if several
 *   threads change the value, or if one changes it several times.
 * - The storage is written by a thread of its own, after a delay. Neither the UI thread nor the
 *   caller waits for the flash.
 *
 * A value that the user has set and that the storage does not have yet is "unsaved". Loading
 * does not replace it, for example if the product calls settings_load() late.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <zephyr/spinlock.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>
#include <zephyr/zbus/zbus.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/language.h>

#include "reins_internal.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

#define TREE         "reins"
#define KEY_LANGUAGE "language"

REINS_LANGUAGE_DEFINE(en, "English");

ZBUS_CHAN_DEFINE(reins_language_chan, struct reins_language_msg, NULL, NULL, ZBUS_OBSERVERS_EMPTY,
		 ZBUS_MSG_INIT(.code = CONFIG_REINS_LANGUAGE_DEFAULT));

/* Protected by the lock */
static struct k_spinlock lock;
/* NULL as long as nobody has chosen one, then the default applies */
static const struct reins_language *chosen;
/* Shown instead of it for a moment, or NULL. This is never saved. */
static const struct reins_language *preview;
#ifdef CONFIG_REINS_SETTINGS_SAVE
static bool unsaved;
/* Counts the calls that want the value saved, to notice one during a write */
static uint32_t version;
static uint8_t failures;
#endif

/*
 * Languages
 */

const struct reins_language *reins_language_next(const struct reins_language *prev)
{
	/* The linker has sorted them by the name of their variable, which ends with the code. */
	STRUCT_SECTION_FOREACH(reins_language, language) {
		if (prev == NULL) {
			return language;
		}
		if (language == prev) {
			prev = NULL;
		}
	}

	return NULL;
}

const struct reins_language *reins_language_find(const char *code)
{
	if (code == NULL) {
		return NULL;
	}

	STRUCT_SECTION_FOREACH(reins_language, language) {
		if (strcmp(language->code, code) == 0) {
			return language;
		}
	}

	return NULL;
}

static const struct reins_language *default_language(void)
{
	const struct reins_language *language = reins_language_find(CONFIG_REINS_LANGUAGE_DEFAULT);

	/* Reins stays off with a wrong default, but the firmware can still ask. */
	return language != NULL ? language : &_reins_language_en;
}

const struct reins_language *reins_language_get(void)
{
	const struct reins_language *language = NULL;

	K_SPINLOCK(&lock) {
		language = preview != NULL ? preview : chosen;
	}

	return language != NULL ? language : default_language();
}

/*
 * The channel
 */

static void announce_handler(struct k_work *work);

static K_WORK_DELAYABLE_DEFINE(announce_work, announce_handler);
static atomic_t to_announce;

static void submit_announcement(k_timeout_t delay)
{
	/* This fails before the UI thread runs. reins_settings_wake() tries again. */
	(void)k_work_schedule_for_queue(reins_backend.work_queue(), &announce_work, delay);
}

static void announce(void)
{
	atomic_set(&to_announce, 1);
	submit_announcement(K_NO_WAIT);
}

static void announce_handler(struct k_work *work)
{
	struct reins_language_msg msg = {0};
	int ret;

	ARG_UNUSED(work);

	if (atomic_get(&to_announce) == 0) {
		return;
	}

	reins_ui_lock();
	if (reins_core_in_transition()) {
		/* The core calls reins_settings_wake() after it. */
		reins_ui_unlock();
		return;
	}
	/* Before the language is read, so that no change gets lost. */
	(void)atomic_clear(&to_announce);
	/* The display comes first, so that a listener finds the new texts there. */
	reins_core_show_language();
	reins_ui_unlock();

	strncpy(msg.code, reins_language_get()->code, sizeof(msg.code) - 1);
	/* The UI thread does not wait for somebody who holds the channel. */
	ret = zbus_chan_pub(&reins_language_chan, &msg, K_NO_WAIT);
	if (ret == -EBUSY || ret == -EAGAIN) {
		atomic_set(&to_announce, 1);
		submit_announcement(REINS_BUSY_DELAY);
	} else if (ret != 0) {
		LOG_ERR("The new language cannot be announced (%d)", ret);
	} else {
		/*
		 * A page that watches the channel updates now. So it is up to date when
		 * something else runs on the UI thread, such as a shell command.
		 */
		reins_ui_lock();
		reins_watch_update_changed();
		reins_ui_unlock();
	}
}

bool reins_settings_announcing(void)
{
	return atomic_get(&to_announce) != 0;
}

/*
 * Saving
 */

#ifdef CONFIG_REINS_SETTINGS_SAVE

/* Tries after the first one, until the next call of reins_language_set() */
#define SAVE_RETRIES 3

/* A storage that has just failed gets some time. */
#define RETRY_DELAY K_MSEC(MAX(CONFIG_REINS_SETTINGS_SAVE_DELAY, 100))

static void save_handler(struct k_work *work);

static K_THREAD_STACK_DEFINE(save_stack, CONFIG_REINS_SETTINGS_STACK_SIZE);
static struct k_work_q save_queue;
static K_WORK_DELAYABLE_DEFINE(save_work, save_handler);

/* Nothing happens if it already waits, so the first change sets the time of the write. */
static void schedule_save(k_timeout_t delay)
{
	(void)k_work_schedule_for_queue(&save_queue, &save_work, delay);
}

static void save_handler(struct k_work *work)
{
	const struct reins_language *language = NULL;
	uint32_t saving = 0;
	bool retry = false;
	bool give_up = false;
	int ret;

	ARG_UNUSED(work);

	K_SPINLOCK(&lock) {
		language = unsaved ? chosen : NULL;
		saving = version;
	}
	if (language == NULL) {
		return;
	}

	/* Nothing happens if it is already done. */
	ret = settings_subsys_init();
	if (ret == 0) {
		ret = settings_save_one(TREE "/" KEY_LANGUAGE, language->code,
					strlen(language->code));
	}

	K_SPINLOCK(&lock) {
		/* Otherwise there is a newer value, and it is scheduled. */
		if (saving != version) {
			K_SPINLOCK_BREAK;
		}
		if (ret == 0) {
			unsaved = false;
		} else if (failures < SAVE_RETRIES) {
			failures++;
			retry = true;
		} else {
			give_up = true;
		}
	}

	if (retry) {
		LOG_WRN("The language cannot be saved (%d), trying again", ret);
		schedule_save(RETRY_DELAY);
	} else if (give_up) {
		LOG_ERR("The language is not saved (%d)", ret);
	}
}

static int save_queue_start(void)
{
	const struct k_work_queue_config config = {.name = "reins_settings"};

	k_work_queue_init(&save_queue);
	k_work_queue_start(&save_queue, save_stack, K_THREAD_STACK_SIZEOF(save_stack),
			   K_LOWEST_APPLICATION_THREAD_PRIO, &config);

	return 0;
}

/* Before Reins, and before anything of the application can set the language */
SYS_INIT(save_queue_start, APPLICATION, 0);

#endif /* CONFIG_REINS_SETTINGS_SAVE */

/*
 * Setting
 */

/* The language that the user sees. Only with the lock. */
static const struct reins_language *visible(const struct reins_language *fallback)
{
	if (preview != NULL) {
		return preview;
	}

	return chosen != NULL ? chosen : fallback;
}

int reins_settings_preview(const char *code)
{
	const struct reins_language *fallback = default_language();
	const struct reins_language *language = NULL;
	bool changed = false;

	if (code != NULL) {
		language = reins_language_find(code);
		if (language == NULL) {
			return -ENOENT;
		}
	}

	K_SPINLOCK(&lock) {
		const struct reins_language *before = visible(fallback);

		preview = language;
		changed = visible(fallback) != before;
	}

	if (changed) {
		announce();
	}

	return 0;
}

int reins_language_set(const char *code)
{
	const struct reins_language *fallback = default_language();
	const struct reins_language *language;
	bool changed = false;
	bool save = false;

	if (code == NULL) {
		return -EINVAL;
	}
	language = reins_language_find(code);
	if (language == NULL) {
		return -ENOENT;
	}

	K_SPINLOCK(&lock) {
		changed = language != visible(fallback);
#ifdef CONFIG_REINS_SETTINGS_SAVE
		/* Also the first choice of the default, and a value that could not be saved. */
		save = language != chosen || unsaved;
		if (save) {
			unsaved = true;
			version++;
			failures = 0;
		}
#endif
		chosen = language;
		preview = NULL;
	}

	if (changed) {
		announce();
	}
#ifdef CONFIG_REINS_SETTINGS_SAVE
	if (save) {
		schedule_save(K_MSEC(CONFIG_REINS_SETTINGS_SAVE_DELAY));
	}
#else
	ARG_UNUSED(save);
#endif

	return 0;
}

/*
 * The settings subsystem
 */

#ifdef CONFIG_SETTINGS

/* A stored value that cannot be used stays in the storage, a later firmware may know it. */
static void load_language(size_t len, settings_read_cb read_cb, void *cb_arg)
{
	const struct reins_language *fallback = default_language();
	const struct reins_language *language = NULL;
	char code[REINS_LANGUAGE_CODE_MAX + 1] = {0};
	bool changed = false;

	if (len > REINS_LANGUAGE_CODE_MAX) {
		LOG_WRN("The saved language has %zu bytes, which is too long", len);
		return;
	}
	if (read_cb(cb_arg, code, len) != (ssize_t)len) {
		LOG_WRN("The saved language cannot be read");
		return;
	}

	/* A zero in the middle must not hide the rest. */
	if (strlen(code) == len) {
		language = reins_language_find(code);
	}
	if (language == NULL) {
		LOG_WRN("The image does not have the saved language");
		return;
	}

	K_SPINLOCK(&lock) {
#ifdef CONFIG_REINS_SETTINGS_SAVE
		if (unsaved) {
			K_SPINLOCK_BREAK;
		}
#endif
		changed = language != (chosen != NULL ? chosen : fallback);
		chosen = language;
	}

	if (changed) {
		announce();
	}
}

static int settings_set(const char *key, size_t len, settings_read_cb read_cb, void *cb_arg)
{
	const char *next;

	/* A length of 0 means that the value is deleted. */
	if (settings_name_steq(key, KEY_LANGUAGE, &next) && next == NULL && len > 0) {
		load_language(len, read_cb, cb_arg);
	}

	/* Never an error, so that one bad value does not stop the others. */
	return 0;
}

/* For settings_save() and settings_save_subtree(), which save at once */
static int settings_export(int (*save)(const char *name, const void *value, size_t len))
{
	const struct reins_language *language = NULL;
	__maybe_unused uint32_t saving = 0;
	int ret;

	K_SPINLOCK(&lock) {
		language = chosen;
#ifdef CONFIG_REINS_SETTINGS_SAVE
		saving = version;
#endif
	}
	/* Without a choice, the storage keeps what it has. */
	if (language == NULL) {
		return 0;
	}

	ret = save(TREE "/" KEY_LANGUAGE, language->code, strlen(language->code));

#ifdef CONFIG_REINS_SETTINGS_SAVE
	bool outdated = false;

	K_SPINLOCK(&lock) {
		/* Another value came in the meantime, and may have been written before this one. */
		outdated = saving != version;
		if (outdated) {
			unsaved = true;
		}
	}
	if (outdated) {
		schedule_save(K_MSEC(CONFIG_REINS_SETTINGS_SAVE_DELAY));
	}
#endif

	return ret;
}

SETTINGS_STATIC_HANDLER_DEFINE(reins, TREE, NULL, settings_set, NULL, settings_export);

#endif /* CONFIG_SETTINGS */

/*
 * Startup
 */

void reins_settings_start(void)
{
#ifdef CONFIG_SETTINGS
	int ret = settings_subsys_init();

	if (ret == 0) {
		ret = settings_load_subtree(TREE);
	}
	if (ret != 0) {
		LOG_ERR("The settings cannot be loaded (%d), Reins continues without them", ret);
	}
#endif

	reins_settings_wake();
}

void reins_settings_wake(void)
{
	if (atomic_get(&to_announce) != 0) {
		submit_announcement(K_NO_WAIT);
	}
#ifdef CONFIG_REINS_SETTINGS_SAVE
	bool waiting = false;

	K_SPINLOCK(&lock) {
		waiting = unsaved && failures == 0;
	}
	if (waiting) {
		schedule_save(K_MSEC(CONFIG_REINS_SETTINGS_SAVE_DELAY));
	}
#endif
}

#ifdef CONFIG_ZTEST
void reins_settings_forget(void)
{
	K_SPINLOCK(&lock) {
		chosen = NULL;
		preview = NULL;
#ifdef CONFIG_REINS_SETTINGS_SAVE
		unsaved = false;
		failures = 0;
#endif
	}
}
#endif
