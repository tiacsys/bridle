/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The rules of the dialogs: which one is visible, what the actions do, and that each
 * callback runs exactly once. There is no display, the dummy backend remembers the dialog.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

/* Action of the product, which the page below a dialog must not get */
#define ACTION_PRODUCT 0x1000

/* One for each dialog that a test opens, the callback counts into it */
struct answer {
	int calls;
	int value;
};

/* What the pages of this file do in their callbacks */
static struct {
	/* open() opens this dialog */
	const struct reins_dialog *in_open;
	/* open() fails after that */
	const char *failing_page;
	/* The action select opens this dialog */
	const struct reins_dialog *on_select;
	int open_result;
	/* The second try right after that */
	int again_result;
	int select_result;
	/* The context of the page that has opened last */
	const struct reins_page_context *ctx;
	int actions;
} pages;

REINS_TEXT_DEFINE(kiosk_title, "Kiosk");

static int page_open(struct reins_page_context *ctx)
{
	pages.ctx = ctx;
	trace_add("open:%s", ctx->page->name);
	if (pages.in_open != NULL) {
		pages.open_result = reins_dialog_open(ctx, pages.in_open);
		pages.again_result = reins_dialog_open(ctx, pages.in_open);
		pages.in_open = NULL;
	}
	if (pages.failing_page != NULL && reins_page_find(pages.failing_page) == ctx->page) {
		return -EIO;
	}

	return 0;
}

static bool page_action(struct reins_page_context *ctx, reins_action_t action)
{
	pages.actions++;
	if (action == REINS_ACTION_SELECT && pages.on_select != NULL) {
		pages.select_result = reins_dialog_open(ctx, pages.on_select);
		return true;
	}

	return false;
}

static void page_close(struct reins_page_context *ctx)
{
	trace_add("close:%s", ctx->page->name);
}

/* Two of these do not fit into the page pool. */
struct large_state {
	uint8_t data[200];
};

#define KIOSK_PAGE(_name, _state)                                                                  \
	REINS_PAGE_DEFINE(kiosk, _name, &kiosk_title, _state, .open = page_open,                   \
			  .action = page_action, .close = page_close)

REINS_APP_DEFINE(kiosk, &kiosk_title, "a", struct reins_no_state);
KIOSK_PAGE(a, struct reins_no_state);
KIOSK_PAGE(b, struct reins_no_state);
KIOSK_PAGE(large1, struct large_state);
KIOSK_PAGE(large2, struct large_state);

static void answered(int value, void *user_data)
{
	struct answer *answer = user_data;

	zassert_equal(k_current_get(), k_work_queue_thread_get(reins_dummy_backend.work_queue()),
		      "the callback is not on the UI thread");
	zassert_true(test_backend_is_locked(), "the callback runs without the lock");
	answer->calls++;
	answer->value = value;
	trace_add("answer:%d", value);
}

static struct answer answers[8];

#define DIALOG(_title, _answer)                                                                    \
	(struct reins_dialog)                                                                      \
	{                                                                                          \
		.title = _title, .answered = answered, .user_data = &answers[_answer],             \
	}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	reins_dummy_sync();
}

static int open_system(const struct reins_dialog *dialog, uint8_t priority)
{
	int id = reins_dialog_open_system(dialog, priority);

	reins_dummy_sync();

	return id;
}

/* The select action of the page opens it. */
static int open_page_dialog(const struct reins_dialog *dialog)
{
	pages.on_select = dialog;
	pages.select_result = 0;
	zassert_true(reins_dummy_action(REINS_ACTION_SELECT));
	pages.on_select = NULL;

	return pages.select_result;
}

static void close_dialog(int id)
{
	zassert_ok(reins_dialog_close(id));
	reins_dummy_sync();
}

static void check_dialog(const char *title)
{
	const struct reins_dialog_view *view = reins_dummy_dialog();

	if (title == NULL) {
		zassert_is_null(view, "%s is visible", view != NULL ? view->dialog->title : "");
		return;
	}
	zassert_not_null(view, "%s is not visible", title);
	zassert_str_equal(view->dialog->title, title);
}

static void check_answer(int number, int value)
{
	zassert_equal(answers[number].calls, 1, "dialog %d: %d calls", number,
		      answers[number].calls);
	zassert_equal(answers[number].value, value, "dialog %d: answer %d", number,
		      answers[number].value);
}

static void before(void *fixture)
{
	const struct reins_dialog_view *view;

	ARG_UNUSED(fixture);

	test_backend_transitions(false);
	test_backend_end_transition();
	test_backend_fail_create(0);
	test_backend_fail_dialog(0);
	memset(&pages, 0, sizeof(pages));
	/* A test that has failed can have left dialogs behind. */
	while ((view = reins_dummy_dialog()) != NULL) {
		reins_dummy_dialog_answer(REINS_DIALOG_CANCELLED);
	}
	zassert_ok(reins_home());
	reins_dummy_sync();
	open_page("kiosk/a");
	memset(answers, 0, sizeof(answers));
	trace_clear();
}

/**
 * @brief Each kind of dialog gives its answer to the callback, once
 *
 * An answer that the dialog does not have is ignored.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_answers)
{
	static const char *const sizes[] = {"Small", "Medium", "Large"};
	struct reins_dialog message = DIALOG("message", 0);
	struct reins_dialog confirm = DIALOG("confirm", 1);
	struct reins_dialog choice = DIALOG("choice", 2);

	confirm.kind = REINS_DIALOG_CONFIRM;
	choice.kind = REINS_DIALOG_CHOICE;
	choice.answers = sizes;
	choice.answer_count = ARRAY_SIZE(sizes);

	zassert_true(open_system(&message, 0) > 0);
	reins_dummy_dialog_answer(1);
	check_dialog("message");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_answer(0, REINS_DIALOG_OK);
	check_dialog(NULL);

	zassert_true(open_system(&confirm, 0) > 0);
	reins_dummy_dialog_answer(2);
	reins_dummy_dialog_answer(REINS_DIALOG_NO);
	check_answer(1, REINS_DIALOG_NO);

	zassert_true(open_system(&choice, 0) > 0);
	reins_dummy_dialog_answer(3);
	reins_dummy_dialog_answer(-2);
	reins_dummy_dialog_answer(2);
	check_answer(2, 2);
}

/**
 * @brief Wrong calls are errors, and their callbacks never run
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_errors)
{
	static const char *const one[] = {NULL};
	struct reins_dialog dialog = DIALOG("first", 0);
	struct reins_dialog wrong = DIALOG(NULL, 1);
	int id;

	zassert_equal(reins_dialog_open_system(NULL, 0), -EINVAL);
	zassert_equal(reins_dialog_open_system(&wrong, 0), -EINVAL, "no title and no text");
	wrong.text = "A text is enough";
	wrong.kind = REINS_DIALOG_CHOICE;
	zassert_equal(reins_dialog_open_system(&wrong, 0), -EINVAL, "no answers");
	wrong.answers = one;
	wrong.answer_count = 1;
	zassert_equal(reins_dialog_open_system(&wrong, 0), -EINVAL, "an answer without text");
	zassert_equal(reins_dialog_open(pages.ctx, &dialog), -EPERM, "not on the UI thread");
	zassert_equal(reins_dialog_close(0), -ENOENT);
	zassert_equal(reins_dialog_close(12345), -ENOENT);

	id = open_page_dialog(&dialog);
	zassert_true(id > 0);
	close_dialog(id);
	zassert_equal(reins_dialog_close(id), -ENOENT, "closed twice");
	check_answer(0, REINS_DIALOG_CANCELLED);
	zassert_equal(answers[1].calls, 0);
}

/**
 * @brief A page has at most one dialog, also while it waits behind a system dialog
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_one_per_page)
{
	struct reins_dialog first = DIALOG("first", 0);
	struct reins_dialog alarm = DIALOG("alarm", 2);

	zassert_true(open_system(&alarm, 0) > 0);
	pages.in_open = &first;
	open_page("kiosk/b");
	zassert_true(pages.open_result > 0);
	zassert_equal(pages.again_result, -EBUSY, "%d", pages.again_result);
	check_dialog("alarm");

	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_dialog("first");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_answer(0, REINS_DIALOG_OK);
}

/**
 * @brief The most important dialog is visible, and a covered one returns with its focus
 *
 * A system dialog covers the dialog of the page, a higher priority covers a lower one, and
 * with the same priority the first one stays.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_priority)
{
	struct reins_dialog page = DIALOG("page", 0);
	struct reins_dialog low = DIALOG("low", 1);
	struct reins_dialog low_too = DIALOG("low too", 2);
	struct reins_dialog high = DIALOG("high", 3);

	zassert_true(open_page_dialog(&page) > 0);
	check_dialog("page");
	zassert_false(reins_dummy_dialog()->system);
	reins_dummy_dialog_focus_set(1);

	zassert_true(open_system(&low, 1) > 0);
	check_dialog("low");
	zassert_true(reins_dummy_dialog()->system);
	zassert_equal(reins_dummy_dialog()->focus, 0, "a new dialog starts at the first answer");
	reins_dummy_dialog_focus_set(2);
	zassert_true(open_system(&low_too, 1) > 0);
	check_dialog("low");
	zassert_true(open_system(&high, REINS_DIALOG_PRIORITY_HIGHEST) > 0);
	check_dialog("high");

	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_dialog("low");
	zassert_equal(reins_dummy_dialog()->focus, 2, "the focus is lost");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_dialog("low too");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_dialog("page");
	zassert_equal(reins_dummy_dialog()->focus, 1, "the focus is lost");
	zassert_equal(answers[0].calls, 0, "the covered dialog has an answer");
}

/**
 * @brief Only a limited number of system dialogs can wait
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_full)
{
	struct reins_dialog dialog = DIALOG("system", 0);
	struct reins_dialog page = DIALOG("page", 1);
	int ids[CONFIG_REINS_DIALOG_WAITING + 1];

	ARRAY_FOR_EACH(ids, i) {
		ids[i] = open_system(&dialog, 0);
		zassert_true(ids[i] > 0, "dialog %zu", i);
	}
	zassert_equal(open_system(&dialog, REINS_DIALOG_PRIORITY_HIGHEST), -ENOSPC);
	/* The dialogs of pages have places of their own. */
	pages.in_open = &page;
	open_page("kiosk/b");
	zassert_true(pages.open_result > 0, "%d", pages.open_result);
	close_dialog(ids[0]);
	zassert_true(open_system(&dialog, 0) > 0);

	while (reins_dummy_dialog() != NULL) {
		reins_dummy_dialog_answer(REINS_DIALOG_OK);
	}
	zassert_equal(answers[0].calls, CONFIG_REINS_DIALOG_WAITING + 2);
	zassert_equal(answers[1].calls, 1);
}

/**
 * @brief A dialog closes when its time is over, also while another one covers it
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_timeout)
{
	struct reins_dialog covered = DIALOG("covered", 0);
	struct reins_dialog top = DIALOG("top", 1);
	struct reins_dialog quick = DIALOG("quick", 2);

	covered.timeout_ms = 100;
	zassert_true(open_system(&covered, 0) > 0);
	zassert_true(open_system(&top, 1) > 0);
	k_msleep(50);
	zassert_equal(answers[0].calls, 0, "too early");
	k_msleep(100);
	reins_dummy_sync();
	check_answer(0, REINS_DIALOG_CANCELLED);
	check_dialog("top");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);

	quick.timeout_ms = 100;
	zassert_true(open_system(&quick, 0) > 0);
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	k_msleep(150);
	reins_dummy_sync();
	check_answer(2, REINS_DIALOG_OK);
}

/**
 * @brief Back and home cancel the dialog of a page, and the page gets no action below it
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_page_actions)
{
	struct reins_dialog first = DIALOG("first", 0);
	struct reins_dialog second = DIALOG("second", 1);

	open_page("kiosk/b");
	zassert_true(open_page_dialog(&first) > 0);
	pages.actions = 0;
	zassert_false(reins_dummy_action(ACTION_PRODUCT));
	zassert_false(reins_dummy_action(REINS_ACTION_SELECT), "select is for the dialog");
	zassert_equal(pages.actions, 0, "the page got an action");

	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	check_answer(0, REINS_DIALOG_CANCELLED);
	check_dialog(NULL);
	zassert_str_equal(test_backend_visible(), "kiosk/b", "back has also left the page");

	zassert_true(open_page_dialog(&second) > 0);
	zassert_true(reins_dummy_action(REINS_ACTION_HOME));
	check_answer(1, REINS_DIALOG_CANCELLED);
	zassert_str_equal(test_backend_visible(), "yard/gate");
}

/**
 * @brief The user has to answer a system dialog, but code can still change the page below
 *
 * The dialog of a page below waits for its turn.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_system_actions)
{
	struct reins_dialog alarm = DIALOG("alarm", 0);
	struct reins_dialog page = DIALOG("page", 1);

	open_page("kiosk/b");
	zassert_true(open_system(&alarm, 0) > 0);
	pages.actions = 0;
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	zassert_true(reins_dummy_action(REINS_ACTION_HOME));
	zassert_false(reins_dummy_action(ACTION_PRODUCT));
	zassert_equal(pages.actions, 0, "the page got an action");
	zassert_str_equal(test_backend_visible(), "kiosk/b");
	check_dialog("alarm");

	pages.in_open = &page;
	open_page("kiosk/a");
	zassert_str_equal(test_backend_visible(), "kiosk/a");
	zassert_true(pages.open_result > 0);
	check_dialog("alarm");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_dialog("page");
	zassert_equal(answers[1].calls, 0);
}

/* The page of the dialog, not the one that has opened last */
static const struct reins_page_context *closing;

static void reopen(int value, void *user_data)
{
	static struct reins_dialog next;

	answered(value, user_data);
	/* The page is closing, so it cannot have a new dialog. */
	pages.open_result = reins_dialog_open(closing, &(const struct reins_dialog){.title = "x"});
	next = DIALOG("next", 1);
	zassert_true(reins_dialog_open_system(&next, 0) > 0);
}

/**
 * @brief The dialog of a page closes with its page, before close()
 *
 * Its callback can open a system dialog, but no dialog of the page that is closing.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_page_closes)
{
	struct reins_dialog dialog = DIALOG("dialog", 0);

	dialog.answered = reopen;
	closing = pages.ctx;
	zassert_true(open_page_dialog(&dialog) > 0);
	trace_clear();
	open_page("kiosk/b");
	zassert_str_equal(trace_get(), "open:b show:kiosk/b hide answer:-1 close:a delete "
				       "dialog:next");
	check_answer(0, REINS_DIALOG_CANCELLED);
	zassert_equal(pages.open_result, -ECANCELED, "%d", pages.open_result);
}

/**
 * @brief The dialog stays if the new page does not open, and the old one stays
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_page_change_fails)
{
	struct reins_dialog dialog = DIALOG("dialog", 0);
	struct reins_dialog other = DIALOG("of b", 1);

	zassert_true(open_page_dialog(&dialog) > 0);
	/* The new page opens a dialog, and then fails. */
	pages.in_open = &other;
	pages.failing_page = "kiosk/b";
	open_page("kiosk/b");
	zassert_str_equal(test_backend_visible(), "kiosk/a");
	check_dialog("dialog");
	zassert_equal(answers[0].calls, 0, "the dialog of the old page is cancelled");
	check_answer(1, REINS_DIALOG_CANCELLED);
}

/**
 * @brief If the old page has to close first, its dialog is cancelled before that
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_page_closes_first)
{
	struct reins_dialog dialog = DIALOG("dialog", 0);

	open_page("kiosk/large1");
	zassert_true(open_page_dialog(&dialog) > 0);
	trace_clear();
	open_page("kiosk/large2");
	zassert_str_equal(trace_get(),
			  "hide answer:-1 close:large1 delete open:large2 show:kiosk/large2");
}

/**
 * @brief A dialog that opens during a transition waits for its end
 *
 * The dialog of the old page is cancelled when the transition starts.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_transition)
{
	struct reins_dialog old = DIALOG("old", 0);
	struct reins_dialog alarm = DIALOG("alarm", 1);
	struct reins_dialog page = DIALOG("page", 2);

	zassert_true(open_page_dialog(&old) > 0);
	test_backend_transitions(true);
	trace_clear();
	pages.in_open = &page;
	open_page("kiosk/b");
	check_answer(0, REINS_DIALOG_CANCELLED);
	zassert_true(open_system(&alarm, 0) > 0);
	check_dialog(NULL);
	test_backend_end_transition();
	check_dialog("alarm");

	/* Code changes the page below the system dialog. */
	trace_clear();
	open_page("kiosk/a");
	check_dialog("alarm");
	test_backend_end_transition();
	check_dialog("alarm");
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	/* The page that had its dialog waiting is gone. */
	check_dialog(NULL);
	check_answer(2, REINS_DIALOG_CANCELLED);
}

/**
 * @brief Without memory, a page gets an error, and a system dialog waits
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_no_memory)
{
	struct reins_dialog page = DIALOG("page", 0);
	struct reins_dialog alarm = DIALOG("alarm", 1);
	struct reins_dialog later = DIALOG("later", 2);

	test_backend_fail_dialog(1);
	zassert_equal(open_page_dialog(&page), -ENOMEM);
	zassert_equal(answers[0].calls, 0);

	test_backend_fail_dialog(2);
	zassert_true(open_system(&alarm, 0) > 0);
	check_dialog(NULL);
	/* Meanwhile, the user can still use the page. */
	pages.actions = 0;
	zassert_false(reins_dummy_action(ACTION_PRODUCT));
	zassert_equal(pages.actions, 1);
	k_msleep(1500);
	reins_dummy_sync();
	check_dialog("alarm");
	zassert_equal(answers[1].calls, 0);

	/* It is accepted while the alarm is visible, and does not fit later. */
	pages.in_open = &later;
	open_page("kiosk/b");
	zassert_true(pages.open_result > 0);
	test_backend_fail_dialog(1);
	reins_dummy_dialog_answer(REINS_DIALOG_OK);
	check_answer(2, REINS_DIALOG_CANCELLED);
	check_dialog(NULL);
}

static void close_from_interrupt(struct k_timer *timer)
{
	int *result = k_timer_user_data_get(timer);
	int id = result[0];

	result[0] = reins_dialog_close(id);
}

/**
 * @brief Each dialog has exactly one callback, also if the answer and a close meet
 *
 * A timer closes the dialog from an interrupt, at different times around the answer.
 *
 * @ingroup bridle_reins_navigation_tests
 */
ZTEST(reins_dialogs, test_close_and_answer)
{
	static struct k_timer timer;
	static int result[1];
	int cancelled = 0;
	const int rounds = 100;

	k_timer_init(&timer, close_from_interrupt, NULL);
	k_timer_user_data_set(&timer, result);

	for (int i = 0; i < rounds; i++) {
		struct reins_dialog dialog = DIALOG("dialog", 0);
		int id;

		memset(answers, 0, sizeof(answers));
		trace_clear();
		id = open_system(&dialog, 0);
		zassert_true(id > 0);
		result[0] = id;
		k_timer_start(&timer, K_TICKS(i % 3), K_NO_WAIT);
		if (i % 2 == 0) {
			k_sleep(K_TICKS(i % 5));
		}
		reins_dummy_dialog_answer(REINS_DIALOG_OK);
		(void)k_timer_status_sync(&timer);
		reins_dummy_sync();

		zassert_equal(answers[0].calls, 1, "round %d: %d calls", i, answers[0].calls);
		if (result[0] == 0) {
			zassert_equal(answers[0].value, REINS_DIALOG_CANCELLED, "round %d", i);
			cancelled++;
		} else {
			zassert_equal(result[0], -ENOENT);
			zassert_equal(answers[0].value, REINS_DIALOG_OK, "round %d", i);
		}
	}
	zassert_true(cancelled > 0 && cancelled < rounds, "only one order was tested: %d",
		     cancelled);
}

ZTEST_SUITE(reins_dialogs, NULL, NULL, before, NULL, NULL);
