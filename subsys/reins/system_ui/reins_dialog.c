/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Keeps all open dialogs, of pages and of the system, and decides which one is visible.
 * How it looks is up to the backend.
 *
 * Other threads and interrupts only add an entry or note that one has to close, both under
 * the spinlock. Everything else happens on the UI thread: only there, an entry goes away and
 * its callback runs. So each callback runs exactly once, also if the user answers at the same
 * moment in which another thread closes the dialog. The first of the two counts.
 */

#include <errno.h>
#include <limits.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/spinlock.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>
#include <bridle/reins/dialog.h>
#include <bridle/reins/text.h>

#include "reins_internal.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

/* How long to wait before the next try if there is not enough widget memory */
#define RETRY_DELAY K_MSEC(500)

/* The visible one and those that wait */
#define SYSTEM_MAX (CONFIG_REINS_DIALOG_WAITING + 1)

/*
 * Room for dialogs of pages: during a page change there are two pages, and each of them can
 * have closed a dialog whose callback has not run yet.
 */
#define PAGE_MAX 4

REINS_TEXT_DEFINE(reins_dialog_ok, "OK");
REINS_TEXT_DEFINE(reins_dialog_yes, "Yes");
REINS_TEXT_DEFINE(reins_dialog_no, "No");
REINS_TEXT_DEFINE(reins_dialog_cancel, "Cancel");

struct entry {
	/* 0 if the entry is free. A higher id is a later dialog. */
	int id;
	/* It has its answer, only the callback is missing. */
	bool done;
	int answer;
	/* The page, or NULL for a dialog of the system */
	const struct reins_page_context *owner;
	uint8_t priority;
	/* Time at which it closes, or 0 */
	int64_t deadline;
	uint16_t focus;
	/* The log already says that it does not fit */
	bool waits_for_memory;
	struct reins_dialog dialog;
};

/* Protects id, done and answer of the entries. Filling a free entry also needs it. */
static struct k_spinlock lock;
static struct entry entries[SYSTEM_MAX + PAGE_MAX];
static int last_id;

/* Only used on the UI thread */
static struct entry *shown;

/* Something has changed that the UI thread has not seen yet */
static atomic_t changed;

static void timer_expired(struct k_timer *timer);
static K_TIMER_DEFINE(timeout_timer, timer_expired, NULL);
static K_TIMER_DEFINE(retry_timer, timer_expired, NULL);

static void notify(void)
{
	(void)atomic_set(&changed, 1);
	reins_core_submit();
}

static void timer_expired(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	notify();
}

static bool has_answers(const struct reins_dialog *dialog)
{
	if ((dialog->answers == NULL && dialog->answer_ids == NULL) || dialog->answer_count == 0 ||
	    dialog->answer_count > INT_MAX) {
		return false;
	}
	for (size_t i = 0; i < dialog->answer_count; i++) {
		if (dialog->answer_ids != NULL ? dialog->answer_ids[i] == NULL
					       : dialog->answers[i] == NULL) {
			return false;
		}
	}

	return true;
}

static bool is_complete(const struct reins_dialog *dialog)
{
	if (dialog == NULL || dialog->kind > REINS_DIALOG_CHOICE) {
		return false;
	}
	if (dialog->title == NULL && dialog->title_id == NULL && dialog->text == NULL &&
	    dialog->text_id == NULL) {
		return false;
	}

	return dialog->kind != REINS_DIALOG_CHOICE || has_answers(dialog);
}

/* The title, or else the message, in English for the log */
static const char *log_name(const struct reins_dialog *dialog)
{
	if (dialog->title_id != NULL) {
		return dialog->title_id->english;
	}
	if (dialog->title != NULL) {
		return dialog->title;
	}

	return dialog->text_id != NULL ? dialog->text_id->english : dialog->text;
}

static struct reins_dialog_view view_of(const struct entry *entry)
{
	bool system = entry->owner == NULL;

	return (struct reins_dialog_view){
		.dialog = &entry->dialog,
		.system = system,
		/* A message and a confirmation have a button that changes nothing anyway. */
		.cancel = !system && entry->dialog.kind == REINS_DIALOG_CHOICE &&
			  !reins_input_offers(REINS_ACTION_BACK),
		.focus = entry->focus,
	};
}

/* With the lock. NULL if there is no free entry. */
static struct entry *add(const struct reins_dialog *dialog, const struct reins_page_context *owner,
			 uint8_t priority)
{
	ARRAY_FOR_EACH_PTR(entries, entry) {
		if (entry->id != 0) {
			continue;
		}

		last_id = last_id == INT_MAX ? 1 : last_id + 1;
		*entry = (struct entry){
			.id = last_id,
			.owner = owner,
			.priority = priority,
			.deadline =
				dialog->timeout_ms > 0 ? k_uptime_get() + dialog->timeout_ms : 0,
			.dialog = *dialog,
		};

		return entry;
	}

	return NULL;
}

int reins_dialog_open(const struct reins_page_context *ctx, const struct reins_dialog *dialog)
{
	struct entry *entry = NULL;
	bool busy = false;
	int id = 0;

	if (ctx == NULL || !is_complete(dialog) || reins_backend.dialog_show == NULL) {
		return -EINVAL;
	}
	if (!reins_core_is_on()) {
		return -ENODEV;
	}
	if (k_is_in_isr() ||
	    k_current_get() != k_work_queue_thread_get(reins_backend.work_queue())) {
		return -EPERM;
	}
	if (!reins_core_takes_dialogs(ctx)) {
		return -ECANCELED;
	}

	/*
	 * The page learns now that there is no memory. While another dialog is visible, nobody
	 * can tell how much memory is free later.
	 */
	if (shown == NULL && reins_backend.dialog_fits != NULL) {
		const struct entry probe = {.owner = ctx, .dialog = *dialog};
		const struct reins_dialog_view view = view_of(&probe);

		if (!reins_backend.dialog_fits(&view)) {
			LOG_WRN("Not enough widget memory for a dialog");
			return -ENOMEM;
		}
	}

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, other) {
			busy = busy || (other->id != 0 && other->owner == ctx && !other->done);
		}
		if (!busy) {
			entry = add(dialog, ctx, 0);
			id = entry != NULL ? entry->id : 0;
		}
	}
	if (id == 0) {
		return -EBUSY;
	}

	notify();

	return id;
}

int reins_dialog_open_system(const struct reins_dialog *dialog, uint8_t priority)
{
	int count = 0;
	int id = 0;

	if (!is_complete(dialog) || reins_backend.dialog_show == NULL) {
		return -EINVAL;
	}
	if (!reins_core_is_on()) {
		return -ENODEV;
	}

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, entry) {
			count += entry->id != 0 && entry->owner == NULL ? 1 : 0;
		}
		if (count < SYSTEM_MAX) {
			struct entry *entry = add(dialog, NULL, priority);

			id = entry != NULL ? entry->id : 0;
		}
	}
	if (id == 0) {
		return -ENOSPC;
	}

	notify();

	return id;
}

/* With the lock */
static bool decide(struct entry *entry, int answer)
{
	if (entry->done) {
		return false;
	}
	entry->done = true;
	entry->answer = answer;

	return true;
}

int reins_dialog_close(int id)
{
	bool closed = false;

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, entry) {
			if (id > 0 && entry->id == id) {
				closed = decide(entry, REINS_DIALOG_CANCELLED);
			}
		}
	}
	if (!closed) {
		return -ENOENT;
	}

	notify();

	return 0;
}

static void answer_shown(int answer)
{
	bool decided = false;

	K_SPINLOCK(&lock) {
		decided = shown != NULL && decide(shown, answer);
	}
	if (decided) {
		notify();
	}
}

void reins_backend_dialog_answer(int answer)
{
	if (shown == NULL) {
		return;
	}
	if (answer != REINS_DIALOG_CANCELLED) {
		size_t count = 1;

		if (shown->dialog.kind == REINS_DIALOG_CONFIRM) {
			count = 2;
		} else if (shown->dialog.kind == REINS_DIALOG_CHOICE) {
			count = shown->dialog.answer_count;
		}
		if (answer < 0 || (size_t)answer >= count) {
			return;
		}
	}

	answer_shown(answer);
}

static void hide(void)
{
	reins_backend.dialog_hide();
	shown = NULL;
}

/*
 * Free the entry, and then call the callback. So the callback can open the next dialog.
 */
static void complete(struct entry *entry)
{
	reins_dialog_cb_t answered = entry->dialog.answered;
	void *user_data = entry->dialog.user_data;
	int answer = REINS_DIALOG_CANCELLED;

	if (entry == shown) {
		hide();
	}
	K_SPINLOCK(&lock) {
		answer = entry->answer;
		entry->id = 0;
	}

	if (answer == REINS_DIALOG_CANCELLED) {
		LOG_INF("Dialog cancelled");
	} else {
		LOG_INF("Dialog answer %d", answer);
	}
	if (answered != NULL) {
		answered(answer, user_data);
	}
}

/* The oldest entry with an answer, among those that were there before this id */
static struct entry *next_done(int newest, const struct reins_page_context *owner, bool all)
{
	struct entry *found = NULL;

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, entry) {
			if (entry->id == 0 || !entry->done || entry->id > newest ||
			    (!all && entry->owner != owner)) {
				continue;
			}
			if (found == NULL || entry->id < found->id) {
				found = entry;
			}
		}
	}

	return found;
}

void reins_dialog_finish(void)
{
	int64_t now = k_uptime_get();
	/* Another thread can open a dialog just when Reins switches off. */
	bool off = !reins_core_is_on();
	struct entry *entry;
	int newest = 0;

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, other) {
			if (other->id != 0 &&
			    (off || (other->deadline != 0 && other->deadline <= now))) {
				(void)decide(other, REINS_DIALOG_CANCELLED);
			}
		}
		/*
		 * A callback can open a dialog and close it at once. That one waits for the next
		 * run, so that this loop ends.
		 */
		newest = last_id;
	}

	while ((entry = next_done(newest, NULL, true)) != NULL) {
		complete(entry);
	}
}

static void cancel(const struct reins_page_context *owner, bool all)
{
	struct entry *entry;

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, other) {
			if (other->id != 0 && (all || other->owner == owner)) {
				(void)decide(other, REINS_DIALOG_CANCELLED);
			}
		}
	}

	while ((entry = next_done(INT_MAX, owner, all)) != NULL) {
		complete(entry);
	}
}

void reins_dialog_page_closes(const struct reins_page_context *ctx)
{
	cancel(ctx, false);
}

void reins_dialog_off(void)
{
	k_timer_stop(&timeout_timer);
	k_timer_stop(&retry_timer);
	/* Reins refuses new dialogs now, so the callbacks cannot open any. */
	cancel(NULL, true);
}

/* The dialog that the user has to see now, or NULL */
static struct entry *most_important(const struct reins_page_context *ctx)
{
	struct entry *found = NULL;

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, entry) {
			if (entry->id == 0 || entry->done ||
			    (entry->owner != NULL && entry->owner != ctx)) {
				continue;
			}
			if (found == NULL ||
			    /* The system comes before the page. */
			    (found->owner != NULL && entry->owner == NULL) ||
			    (entry->owner == NULL &&
			     (entry->priority > found->priority ||
			      (entry->priority == found->priority && entry->id < found->id)))) {
				found = entry;
			}
		}
	}

	return found;
}

/* Wake up when the next dialog runs out of time. */
static void start_timeout_timer(void)
{
	int64_t next = 0;

	K_SPINLOCK(&lock) {
		ARRAY_FOR_EACH_PTR(entries, entry) {
			if (entry->id != 0 && !entry->done && entry->deadline != 0 &&
			    (next == 0 || entry->deadline < next)) {
				next = entry->deadline;
			}
		}
	}

	if (next != 0) {
		k_timer_start(&timeout_timer, K_TIMEOUT_ABS_MS(next), K_NO_WAIT);
	} else {
		k_timer_stop(&timeout_timer);
	}
}

static void show(struct entry *entry)
{
	const struct reins_dialog_view view = view_of(entry);

	if (reins_backend.dialog_show(&view)) {
		shown = entry;
		/* The user has not seen the dialog when these actions happened. */
		reins_input_flush();
		LOG_INF("Dialog: %s", log_name(&entry->dialog));
		return;
	}

	if (entry->owner != NULL) {
		/* It was accepted, but it did not fit when its turn came. */
		LOG_ERR("Not enough widget memory for the dialog of a page, it is cancelled");
		K_SPINLOCK(&lock) {
			(void)decide(entry, REINS_DIALOG_CANCELLED);
		}
		notify();
		return;
	}

	/* A dialog of the system must not get lost. */
	if (!entry->waits_for_memory) {
		LOG_ERR("Not enough widget memory for a dialog of the system, it waits");
		entry->waits_for_memory = true;
	}
	k_timer_start(&retry_timer, RETRY_DELAY, K_NO_WAIT);
}

bool reins_dialog_update(const struct reins_page_context *ctx)
{
	struct entry *wanted;

	/* Before the look at the entries, so that no change gets lost. */
	(void)atomic_clear(&changed);
	wanted = most_important(ctx);

	if (shown != wanted) {
		if (shown != NULL) {
			/* It returns later, with the same focus. */
			shown->focus = reins_backend.dialog_focus_get();
			hide();
		}
		if (wanted != NULL) {
			show(wanted);
		}
	}
	start_timeout_timer();

	return shown != NULL;
}

bool reins_dialog_is_busy(void)
{
	return atomic_get(&changed) != 0;
}

enum reins_dialog_take reins_dialog_take_action(reins_action_t action)
{
	bool system;

	if (shown == NULL) {
		return REINS_DIALOG_TAKE_NONE;
	}
	system = shown->owner == NULL;

	if (action != REINS_ACTION_BACK && action != REINS_ACTION_HOME) {
		return REINS_DIALOG_TAKE_PASS;
	}
	if (system) {
		/* The user has to answer first. */
		return REINS_DIALOG_TAKE_DONE;
	}

	answer_shown(REINS_DIALOG_CANCELLED);

	return action == REINS_ACTION_HOME ? REINS_DIALOG_TAKE_HOME : REINS_DIALOG_TAKE_DONE;
}

const struct reins_dialog *reins_dialog_visible(bool *system)
{
	if (shown == NULL) {
		return NULL;
	}
	*system = shown->owner == NULL;

	return &shown->dialog;
}
