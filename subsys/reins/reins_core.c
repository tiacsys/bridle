/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Start reading here. This file starts Reins, takes the requests of the
 * navigation API, and changes the page. All of it runs in one work item on the
 * UI thread, only the requests come from other threads.
 *
 * A state machine says what the GUI as a whole does: it shows a page, it shows a dialog above
 * the page, or it moves from one page to the next. It does not know where back leads, this is
 * in the functions below. Which dialog is visible is in system_ui/reins_dialog.c.
 *
 * The apps and pages of the image are in reins_registry.c, and the input devices
 * in reins_input.c. How a page learns about new values is in reins_watch.c. A page that is not open
 * exists only as a record, see reins_back_stack.h.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/smf.h>
#include <zephyr/spinlock.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/reins.h>

#include "reins_back_stack.h"
#include "reins_internal.h"
#include "reins_page_pool.h"

LOG_MODULE_REGISTER(reins, CONFIG_REINS_LOG_LEVEL);

enum request_type {
	REQUEST_NONE,
	REQUEST_OPEN,
	REQUEST_REPLACE,
	REQUEST_BACK,
	REQUEST_HOME,
};

struct request {
	enum request_type type;
	/* Only for open and replace */
	struct reins_record target;
};

/* A page that is visible, or takes part in a page change */
struct open_page {
	struct reins_record record;
	struct reins_page_context ctx;
#ifdef CONFIG_REINS_DIALOG
	/* It is open and not closing */
	bool takes_dialogs;
#endif
};

/* Which page is visible after a page change */
enum outcome {
	OUTCOME_TARGET,
	OUTCOME_PREVIOUS,
	OUTCOME_HOME,
	/* None, Reins is off */
	OUTCOME_OFF,
};

/* What the user sees during a page change */
enum effect {
	EFFECT_NONE,
	EFFECT_FORWARD,
	EFFECT_BACKWARD,
};

/* States of the GUI as a whole */
enum gui_state {
	STATE_PAGE,
#ifdef CONFIG_REINS_DIALOG
	STATE_DIALOG,
#endif
	STATE_TRANSITION,
};

/* Shared with other threads, protected by the lock */
static struct k_spinlock lock;
static struct request pending;
static bool accepting;

/* Only used on the UI thread */
static struct open_page slots[2];
static struct open_page *visible;
/* The old page during a transition, otherwise NULL */
static struct open_page *leaving;
/* Home is not on the back stack, so it can never be dropped from there. */
static struct reins_record home;
static bool started;
static struct smf_ctx gui;

/* Set by the backend, from any context */
static atomic_t transition_done;

static void work_handler(struct k_work *work);
static K_WORK_DEFINE(work, work_handler);

/*
 * Page changes
 */

static bool is_home(const struct reins_record *record)
{
	return record->page == home.page && record->args_size == 0;
}

static bool is_same(const struct reins_record *a, const struct reins_record *b)
{
	return a->page == b->page && a->args_size == b->args_size &&
	       memcmp(a->args, b->args, a->args_size) == 0;
}

/* Get the memory and the container. False if there is not enough memory. */
static bool prepare(struct open_page *slot, const struct reins_record *record)
{
	const struct reins_page *page = record->page;
	void *state = reins_page_pool_alloc(page->state_size);
	void *container;

	if (state == NULL) {
		return false;
	}

	container = reins_backend.container_create(page);
	if (container == NULL) {
		reins_page_pool_free(state);
		return false;
	}

	slot->record = *record;
	slot->ctx = (struct reins_page_context){
		.page = page,
		.state = state,
		.app_state = page->app->state,
		.args = record->args_size > 0 ? slot->record.args : NULL,
		.args_size = record->args_size,
		.depth = record->depth,
		.container = container,
	};
#ifdef CONFIG_REINS_DIALOG
	slot->takes_dialogs = true;
#endif

	return true;
}

/* Before close(), so that the callback of its dialog still finds the page and its state. */
static void cancel_dialog(struct open_page *slot)
{
#ifdef CONFIG_REINS_DIALOG
	slot->takes_dialogs = false;
	reins_dialog_page_closes(&slot->ctx);
#else
	ARG_UNUSED(slot);
#endif
}

static void release(struct open_page *slot)
{
	reins_backend.container_delete(slot->ctx.container);
	reins_page_pool_free(slot->ctx.state);
}

/* Move from the visible page to this one. False if the page has to change at once. */
static bool start_transition(struct open_page *slot, enum effect effect)
{
	if (!IS_ENABLED(CONFIG_REINS_PAGE_TRANSITIONS) || effect == EFFECT_NONE ||
	    visible == NULL || reins_backend.transition_start == NULL) {
		return false;
	}

	/* Before the start, because the transition can be very short. */
	(void)atomic_clear(&transition_done);
	if (!reins_backend.transition_start(visible->ctx.container, slot->ctx.container,
					    effect == EFFECT_FORWARD ? REINS_DIRECTION_FORWARD
								     : REINS_DIRECTION_BACKWARD)) {
		return false;
	}
	leaving = visible;

	return true;
}

/*
 * Open a prepared page and show it. On an error, everything is released. The listener of the
 * page that was open before has to be off, because it can be the same page.
 */
static int enter(struct open_page *slot, bool restore_focus, enum effect effect)
{
	const struct reins_page *page = slot->ctx.page;
	int ret;

	/* Before open, so that no change is missed after it. */
	reins_watch_start(page);
	ret = page->open(&slot->ctx);
	if (ret != 0) {
		reins_watch_stop(page);
		cancel_dialog(slot);
		release(slot);
		return ret;
	}

	/* The user never sees the page without its values. */
	reins_watch_update_all(&slot->ctx);

	if (restore_focus) {
		reins_backend.focus_set(slot->ctx.container, slot->record.focus);
	}
	/* The backend may draw at once when it shows the container, so the bar comes first. */
	reins_status_bar_show(&slot->ctx);
	if (!start_transition(slot, effect)) {
		reins_backend.container_show(slot->ctx.container);
	}
	visible = slot;

	return 0;
}

static void leave(struct open_page *slot)
{
	cancel_dialog(slot);
	if (slot->ctx.page->close != NULL) {
		slot->ctx.page->close(&slot->ctx);
	}
	release(slot);
}

/* Open a page while no other page is open. */
static int open_alone(const struct reins_record *record, bool restore_focus)
{
	int ret;

	visible = NULL;
	ret = prepare(&slots[0], record) ? enter(&slots[0], restore_focus, EFFECT_NONE) : -ENOMEM;
	if (ret != 0) {
		LOG_ERR("Page %s/%s does not open (%d)", record->page->app->name,
			record->page->name, ret);
	}

	return ret;
}

/* Not even the home page opens. */
static void give_up(void)
{
	if (IS_ENABLED(CONFIG_REINS_HOME_FAILURE_PANIC)) {
		LOG_ERR("The home page does not open, this is a fatal error");
		k_panic();
	}

	LOG_ERR("The home page does not open, Reins switches off");
	K_SPINLOCK(&lock) {
		accepting = false;
		pending.type = REQUEST_NONE;
	}
	reins_back_stack_clear();
	reins_status_bar_show(NULL);
	reins_dialog_off();
}

/*
 * Change to another page. If possible, the new page opens before the old one
 * closes. Then the old page simply stays if something goes wrong. If the two do
 * not fit into memory together, the old page has to close first, and there is no transition.
 */
static enum outcome change_page(const struct reins_record *target, bool restore_focus,
				enum effect effect)
{
	struct open_page *old = visible;
	struct reins_record previous = {0};

	if (old != NULL) {
		struct open_page *new = old == &slots[0] ? &slots[1] : &slots[0];

		if (prepare(new, target)) {
			int ret;

			reins_watch_stop(old->ctx.page);
			ret = enter(new, restore_focus, effect);
			if (ret != 0) {
				LOG_ERR("Page %s/%s does not open (%d), %s/%s stays open",
					target->page->app->name, target->page->name, ret,
					old->ctx.page->app->name, old->ctx.page->name);
				/* It has missed what has changed in the meantime. */
				reins_watch_start(old->ctx.page);
				reins_watch_update_all(&old->ctx);
				return OUTCOME_PREVIOUS;
			}
			if (leaving == NULL) {
				leave(old);
			} else {
				/* The old page goes for sure, its dialog does not stay. */
				cancel_dialog(old);
			}
			return OUTCOME_TARGET;
		}

		LOG_DBG("%s/%s closes first, there is not enough memory for both pages",
			old->ctx.page->app->name, old->ctx.page->name);
		previous = old->record;
		reins_watch_stop(old->ctx.page);
		leave(old);
	}

	if (open_alone(target, restore_focus) == 0) {
		return OUTCOME_TARGET;
	}

	if (old != NULL) {
		LOG_WRN("Returning to %s/%s", previous.page->app->name, previous.page->name);
		if (open_alone(&previous, true) == 0) {
			return OUTCOME_PREVIOUS;
		}
	}

	if (!is_home(target) && !is_home(&previous)) {
		LOG_WRN("Returning to the home page");
		if (open_alone(&home, true) == 0) {
			return OUTCOME_HOME;
		}
	}

	give_up();

	return OUTCOME_OFF;
}

/*
 * Requests
 */

static void go_home(enum effect effect)
{
	if (is_home(&visible->record)) {
		return;
	}

	if (change_page(&home, true, effect) == OUTCOME_TARGET) {
		reins_back_stack_clear();
		LOG_INF("Home: %s/%s", home.page->app->name, home.page->name);
	}
}

/*
 * Where back leads from a page if the back stack is empty: to the default page of its app. NULL
 * if it leads to the home page instead, because the page is the default page itself, or because
 * the home page is the default page of this app.
 */
static const struct reins_page *main_page(const struct reins_record *record)
{
	const struct reins_page *page;

	if (IS_ENABLED(CONFIG_REINS_BACK_TO_OPENER) || is_home(record)) {
		return NULL;
	}

	/* The name of the app alone means its default page. */
	page = reins_page_find(record->page->app->name);

	return page == record->page || page == home.page ? NULL : page;
}

/* Steps back to the home page from a page with nothing below it on the back stack */
static uint8_t depth_alone(const struct reins_record *record)
{
	return main_page(record) != NULL ? 2 : 1;
}

/* Steps back to the home page from a page that is about to open on top of this one */
static uint8_t depth_above(const struct reins_record *current)
{
	size_t count = reins_back_stack_count();

	if (count < CONFIG_REINS_BACK_STACK_SIZE) {
		return current->depth + 1;
	}

	/* The oldest page is going to be dropped, so back can lead another way at the end. */
	return count + depth_alone(count > 1 ? reins_back_stack_at(1) : current);
}

/* The page was opened directly, so the user has not seen the default page of its app yet. */
static void go_to_main_page(const struct reins_page *page)
{
	const struct reins_record target = {.page = page, .depth = 1};

	switch (change_page(&target, false, EFFECT_BACKWARD)) {
	case OUTCOME_TARGET:
		LOG_INF("Back: %s/%s", page->app->name, page->name);
		break;
	case OUTCOME_PREVIOUS:
		/* Otherwise the user could never leave the page with back. */
		go_home(EFFECT_NONE);
		break;
	default:
		break;
	}
}

static void go_back(void)
{
	const struct reins_record *top = reins_back_stack_top();
	struct reins_record target;

	if (top == NULL) {
		const struct reins_page *page = main_page(&visible->record);

		if (page != NULL) {
			go_to_main_page(page);
		} else {
			go_home(EFFECT_BACKWARD);
		}
		return;
	}

	target = *top;
	/* Its own value is too large if the stack has dropped a page below it. */
	target.depth = visible->record.depth - 1;
	switch (change_page(&target, true, EFFECT_BACKWARD)) {
	case OUTCOME_TARGET:
		reins_back_stack_pop();
		LOG_INF("Back: %s/%s", target.page->app->name, target.page->name);
		break;
	case OUTCOME_HOME:
		reins_back_stack_clear();
		break;
	default:
		break;
	}
}

static void go_to(struct reins_record target, bool keep_current)
{
	struct reins_record current = visible->record;

	if (is_home(&target)) {
		go_home(EFFECT_BACKWARD);
		return;
	}
	if (is_same(&target, &current)) {
		return;
	}

	if (keep_current && !is_home(&current)) {
		target.depth = depth_above(&current);
	} else if (reins_back_stack_count() == 0) {
		/* On top of the home page, or instead of it */
		target.depth = depth_alone(&target);
	} else {
		target.depth = current.depth;
	}

	switch (change_page(&target, false, EFFECT_FORWARD)) {
	case OUTCOME_TARGET:
		if (keep_current && !is_home(&current)) {
			reins_back_stack_push(&current);
		}
		LOG_INF("%s: %s/%s", keep_current ? "Open" : "Replace", target.page->app->name,
			target.page->name);
		break;
	case OUTCOME_HOME:
		reins_back_stack_clear();
		break;
	default:
		break;
	}
}

static void handle_request(const struct request *request)
{
	/* Remember the focus now, the page may be gone after the change. */
	visible->record.focus = reins_backend.focus_get(visible->ctx.container);
	if (is_home(&visible->record)) {
		home.focus = visible->record.focus;
	}

	switch (request->type) {
	case REQUEST_OPEN:
		go_to(request->target, true);
		break;
	case REQUEST_REPLACE:
		go_to(request->target, false);
		break;
	case REQUEST_BACK:
		go_back();
		break;
	case REQUEST_HOME:
		go_home(EFFECT_BACKWARD);
		break;
	default:
		break;
	}
}

/*
 * States
 */

static enum smf_state_result page_run(void *obj);

#ifdef CONFIG_REINS_PAGE_TRANSITIONS

static enum smf_state_result transition_run(void *obj);
static void transition_exit(void *obj);

#endif

/* A dialog does not stop page changes, so both states run the same function. */
static const struct smf_state states[] = {
	[STATE_PAGE] = SMF_CREATE_STATE(NULL, page_run, NULL, NULL, NULL),
#ifdef CONFIG_REINS_DIALOG
	[STATE_DIALOG] = SMF_CREATE_STATE(NULL, page_run, NULL, NULL, NULL),
#endif
#ifdef CONFIG_REINS_PAGE_TRANSITIONS
	[STATE_TRANSITION] = SMF_CREATE_STATE(NULL, transition_run, transition_exit, NULL, NULL),
#endif
};

static enum smf_state_result page_run(void *obj)
{
	struct request request;
	k_spinlock_key_t key;

	ARG_UNUSED(obj);

	/* A callback of a dialog can request a page, so this comes first. */
	reins_dialog_finish();

	key = k_spin_lock(&lock);
	/* Not before the lock of the toolkit, so the last request wins, also after a long wait. */
	request = pending;
	pending.type = REQUEST_NONE;
	k_spin_unlock(&lock, key);

	if (request.type != REQUEST_NONE) {
		handle_request(&request);
	}

	if (leaving != NULL) {
		smf_set_state(&gui, &states[STATE_TRANSITION]);
	} else {
#ifdef CONFIG_REINS_DIALOG
		const struct smf_state *next = &states[STATE_PAGE];

		if (reins_dialog_update(visible != NULL ? &visible->ctx : NULL)) {
			next = &states[STATE_DIALOG];
		}
		if (gui.current != next) {
			smf_set_state(&gui, next);
		}
#endif
		reins_input_wake();
	}

	return SMF_EVENT_HANDLED;
}

#ifdef CONFIG_REINS_PAGE_TRANSITIONS

/* Requests wait until the transition is over. */
static enum smf_state_result transition_run(void *obj)
{
	ARG_UNUSED(obj);

	if (atomic_clear(&transition_done) != 0) {
		smf_set_state(&gui, &states[STATE_PAGE]);
		/* For a request or an action that has waited */
		k_work_submit_to_queue(reins_backend.work_queue(), &work);
	}

	return SMF_EVENT_HANDLED;
}

/* The rest of the page change, in the same order as without a transition */
static void transition_exit(void *obj)
{
	ARG_UNUSED(obj);

	reins_backend.container_show(visible->ctx.container);
	leave(leaving);
	leaving = NULL;
	/* A change of the language has waited for this. */
	reins_settings_wake();
}

void reins_backend_transition_done(void)
{
	atomic_set(&transition_done, 1);
	k_work_submit_to_queue(reins_backend.work_queue(), &work);
}

#endif /* CONFIG_REINS_PAGE_TRANSITIONS */

/*
 * Navigation API
 */

static int submit(const struct request *request)
{
	k_spinlock_key_t key = k_spin_lock(&lock);
	bool accepted = accepting;

	if (accepted) {
		pending = *request;
	}
	k_spin_unlock(&lock, key);

	if (!accepted) {
		return -ENODEV;
	}

	k_work_submit_to_queue(reins_backend.work_queue(), &work);

	return 0;
}

#ifdef CONFIG_REINS_DIALOG
void reins_core_submit(void)
{
	k_work_submit_to_queue(reins_backend.work_queue(), &work);
}

bool reins_core_takes_dialogs(const struct reins_page_context *ctx)
{
	ARRAY_FOR_EACH_PTR(slots, slot) {
		if (ctx == &slot->ctx) {
			return slot->takes_dialogs;
		}
	}

	return false;
}
#endif

bool reins_core_page_change_first(void)
{
	bool waiting = false;

	K_SPINLOCK(&lock) {
		waiting = pending.type != REQUEST_NONE;
	}
	/* A dialog that is about to appear or to close also comes first. */
	waiting = waiting || reins_dialog_is_busy();

	if (waiting) {
		/*
		 * A thread with a low priority may have been interrupted before it could do
		 * this. Nothing happens if it is already in the queue.
		 */
		k_work_submit_to_queue(reins_backend.work_queue(), &work);
	}

	return waiting || leaving != NULL;
}

static int submit_page(enum request_type type, const char *name, const void *args, size_t args_size)
{
	struct request request = {.type = type};

	if (args == NULL && args_size > 0) {
		return -EINVAL;
	}
	if (args_size > sizeof(request.target.args)) {
		return -EMSGSIZE;
	}

	request.target.page = reins_page_find(name);
	if (request.target.page == NULL) {
		return -ENOENT;
	}

	request.target.args_size = args_size;
	if (args_size > 0) {
		memcpy(request.target.args, args, args_size);
	}

	return submit(&request);
}

int reins_open(const char *name, const void *args, size_t args_size)
{
	return submit_page(REQUEST_OPEN, name, args, args_size);
}

int reins_replace(const char *name, const void *args, size_t args_size)
{
	return submit_page(REQUEST_REPLACE, name, args, args_size);
}

int reins_back(void)
{
	return submit(&(struct request){.type = REQUEST_BACK});
}

int reins_home(void)
{
	return submit(&(struct request){.type = REQUEST_HOME});
}

/* The only place that knows what the device offers, besides touch on a page. */
static bool offers(reins_action_t action, bool has_status_bar)
{
	return reins_input_offers(action) ||
	       (has_status_bar && action != 0 && action == reins_status_bar_control());
}

bool reins_can(reins_action_t action)
{
	return offers(action, true);
}

bool reins_core_back_button_needed(uint8_t depth, bool offers_back, bool offers_home)
{
	if (depth == 0 || offers_back) {
		return false;
	}

	/* Home only replaces back if no page is skipped. */
	return depth > 1 || !offers_home;
}

bool reins_needs_back_button(const struct reins_page_context *ctx)
{
	bool has_status_bar = !ctx->page->hide_status_bar;

	return reins_core_back_button_needed(ctx->depth, offers(REINS_ACTION_BACK, has_status_bar),
					     offers(REINS_ACTION_HOME, has_status_bar));
}

bool reins_backend_action(reins_action_t action)
{
	const struct reins_page *page;

	if (visible == NULL) {
		return false;
	}

	switch (reins_dialog_take_action(action)) {
	case REINS_DIALOG_TAKE_DONE:
		return true;
	case REINS_DIALOG_TAKE_PASS:
		return false;
	case REINS_DIALOG_TAKE_HOME:
		return reins_home() == 0;
	default:
		break;
	}

	if (action == REINS_ACTION_HOME) {
		return reins_home() == 0;
	}

	page = visible->ctx.page;
	if (page->action != NULL && page->action(&visible->ctx, action)) {
		return true;
	}

	return action == REINS_ACTION_BACK && reins_back() == 0;
}

void reins_core_trigger(reins_action_t action)
{
	const char *name = reins_action_name(action);

	if (name != NULL) {
		LOG_INF("Action %s", name);
	} else {
		LOG_INF("Action 0x%04x", action);
	}
	reins_backend.action(action);
}

bool reins_core_is_on(void)
{
	bool on = false;

	K_SPINLOCK(&lock) {
		on = accepting;
	}

	return on;
}

bool reins_core_is_idle(void)
{
	bool idle = false;

	K_SPINLOCK(&lock) {
		idle = pending.type == REQUEST_NONE;
	}

	return started && idle && leaving == NULL && !reins_dialog_is_busy() &&
	       !reins_settings_announcing();
}

#ifdef CONFIG_REINS_LANGUAGE_SWITCHABLE
bool reins_core_in_transition(void)
{
	return leaving != NULL;
}

void reins_core_show_language(void)
{
	if (visible == NULL) {
		return;
	}
	if (reins_backend.language_changed != NULL) {
		reins_backend.language_changed();
	}
	reins_status_bar_show(&visible->ctx);
}
#endif

const struct reins_page *reins_core_visible(void)
{
	return visible != NULL ? visible->record.page : NULL;
}

struct reins_page_context *reins_core_visible_context(void)
{
	return visible != NULL ? &visible->ctx : NULL;
}

void reins_core_wake(void)
{
	k_work_submit_to_queue(reins_backend.work_queue(), &work);
	reins_status_bar_wake();
	reins_watch_wake();
	reins_settings_wake();
}

/*
 * Startup
 */

static void run_startup_handlers(void)
{
	STRUCT_SECTION_FOREACH(reins_startup, startup) {
		int ret = startup->handler();

		if (ret != 0) {
			LOG_ERR("Startup handler %s failed (%d), Reins continues", startup->name,
				ret);
		}
	}
}

static void init_apps(void)
{
	STRUCT_SECTION_FOREACH(reins_app, app) {
		if (app->init != NULL) {
			app->init(app->state);
		}
	}
}

static void open_first_page(void)
{
	if (change_page(&home, false, EFFECT_NONE) == OUTCOME_TARGET) {
		LOG_INF("Started: %s/%s", home.page->app->name, home.page->name);
	}
}

static void work_handler(struct k_work *item)
{
	bool first = !started;

	ARG_UNUSED(item);

	if (first) {
		started = true;
		/* Without the lock, because these belong to the product and can take long. */
		run_startup_handlers();
		/* After them, because one can make the storage ready, and before any page. */
		reins_settings_start();
	}

	reins_ui_lock();
	if (first) {
		smf_set_initial(&gui, &states[STATE_PAGE]);
		/* All of them before any page, because the launcher or a page can use other apps.
		 */
		init_apps();
		open_first_page();
	}
	(void)smf_run_state(&gui);
	reins_ui_unlock();
}

static int reins_init(void)
{
	int ret;

	if (reins_registry_check() > 0) {
		LOG_ERR("Reins stays off, because its configuration has errors");
		return -EINVAL;
	}

	ret = reins_backend.init();
	if (ret != 0) {
		LOG_ERR("Reins stays off, because its backend failed (%d)", ret);
		return ret;
	}

	/* Reins itself works, so it does not stay off. */
	(void)reins_watch_check();

	home.page = reins_page_find(CONFIG_REINS_HOME);

	K_SPINLOCK(&lock) {
		accepting = true;
	}
	k_work_submit_to_queue(reins_backend.work_queue(), &work);
	reins_input_start();

	return 0;
}

SYS_INIT(reins_init, APPLICATION, CONFIG_REINS_INIT_PRIORITY);
