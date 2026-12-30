/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Claims block the methods that control, and never come in the middle of a method. */

#include <string.h>

#include "client.h"
#include "services.h"

RPC_GROUP_DECLARE(heater);
RPC_GROUP_DECLARE(script);

RPC_CLAIM_DEFINE(of_script, script);
RPC_CLAIM_DEFINE(of_script_start, script);
RPC_CLAIM_DEFINE(of_heater, heater);
RPC_CLAIM_ALL_DEFINE(of_nobody);

struct rpc_claim *const script_claim = &of_script;
struct rpc_claim *const start_claim = &of_script_start;
struct rpc_claim *const heater_claim = &of_heater;
struct rpc_claim *const free_claim = &of_nobody;

/* Read the event of a claim. A group that is NULL means: all groups are blocked. */
static void expect_claim(struct connection *connection, const char *reason, const char *group)
{
	const struct claim_event *event = &answer.from_device_event_m.claim_event_m;
	const struct claim *claim = &event->claim_event_current_claim_m;

	zassert_true(read_answer(connection, SOON), "There is no event");
	zassert_equal(answer.from_device_choice, from_device_event_m_c);
	zassert_equal(answer.from_device_event_m.event_choice, claim_event_m_c);
	zassert_equal(event->claim_event_current_choice, claim_event_current_claim_m_c);
	zassert_true(same(&claim->claim_reason, reason));
	if (group == NULL) {
		zassert_equal(claim->claim_free_choice, claim_free_null_m_c);
	} else {
		zassert_equal(claim->claim_free_choice, claim_free_tstr_c);
		zassert_true(same(&claim->claim_free_tstr, group));
	}
}

static void expect_no_claim(struct connection *connection)
{
	zassert_true(read_answer(connection, SOON), "There is no event");
	zassert_equal(answer.from_device_choice, from_device_event_m_c);
	zassert_equal(answer.from_device_event_m.event_choice, claim_event_m_c);
	zassert_equal(answer.from_device_event_m.claim_event_m.claim_event_current_choice,
		      claim_event_current_null_m_c);
}

static void expect_busy(struct connection *connection, const char *group, const char *method,
			const char *reason)
{
	int runs = services.runs;

	/* The claim comes before the parameters: a wrong parameter gives the same error. */
	call_method(connection, group, method);
	expect_error(RPC_ERROR_BUSY, NULL);
	zassert_true(same(&answer.from_device_error_m.error_reason, reason));
	zassert_equal(services.runs, runs);
}

ZTEST(rpc, test_claim)
{
	open_session(&one);
	rpc_claim_take(script_claim, "script %s, run %d", "assay", 12);
	expect_claim(&one, "script assay, run 12", "script");

	expect_busy(&one, "heater", "off", "script assay, run 12");
	expect_busy(&one, "heater", "set", "script assay, run 12");
	/* Methods that read, and the own group */
	call_method(&one, "heater", "state");
	expect_result();
	call_with(&one, "script", "start", TEXT("name", "assay"));
	expect_result();

	rpc_claim_release(script_claim);
	expect_no_claim(&one);
	call_method(&one, "heater", "off");
	expect_result();
}

ZTEST(rpc, test_claim_without_group)
{
	open_session(&one);
	rpc_claim_take(free_claim, "update");
	expect_claim(&one, "update", NULL);
	expect_busy(&one, "heater", "off", "update");
	expect_busy(&one, "script", "start", "update");
}

/* A client that comes later knows the claim from hello. */
ZTEST(rpc, test_claim_before_the_session)
{
	const struct hello *hello = &answer.from_device_hello_m;

	rpc_claim_take(script_claim, "script assay");
	open_session(&one);
	zassert_equal(hello->map_claim_choice, map_claim_claim_m_c);
	zassert_true(same(&hello->map_claim_claim_m.claim_reason, "script assay"));
	zassert_true(same(&hello->map_claim_claim_m.claim_free_tstr, "script"));
	zassert_false(read_answer(&one, SOON), "The client knows this claim already");
	expect_busy(&one, "heater", "off", "script assay");
}

ZTEST(rpc, test_two_claims)
{
	open_session(&one);
	rpc_claim_take(script_claim, "script");
	expect_claim(&one, "script", "script");
	rpc_claim_take(heater_claim, "heater");
	expect_claim(&one, "script", NULL);
	/* Each group sees the claim that blocks it. */
	expect_busy(&one, "heater", "off", "script");
	expect_busy(&one, "script", "start", "heater");

	rpc_claim_release(script_claim);
	expect_claim(&one, "heater", "heater");
	call_method(&one, "heater", "off");
	expect_result();
	expect_busy(&one, "script", "start", "heater");
	rpc_claim_release(heater_claim);
	expect_no_claim(&one);
}

/* Nothing blocks the method that stops a script. */
ZTEST(rpc, test_claim_does_not_block_always)
{
	rpc_claim_take(heater_claim, "heater");
	open_session(&one);
	expect_busy(&one, "script", "start", "heater");
	call_method(&one, "script", "stop");
	expect_result();
	rpc_claim_take(free_claim, "update");
	expect_claim(&one, "heater", NULL);
	call_method(&one, "script", "stop");
	expect_result();
	zassert_equal(services.stops, 2);
}

/* One claim for the start of a script, and one for its run: there is no gap between them. */
ZTEST(rpc, test_two_claims_of_one_group)
{
	open_session(&one);
	rpc_claim_take(start_claim, "start");
	expect_claim(&one, "start", "script");
	rpc_claim_take(script_claim, "run 1");
	expect_busy(&one, "heater", "off", "start");
	rpc_claim_release(start_claim);
	expect_claim(&one, "run 1", "script");
	expect_busy(&one, "heater", "off", "run 1");

	/* A second start fails and releases only its own claim. */
	rpc_claim_take(start_claim, "start");
	rpc_claim_release(start_claim);
	expect_busy(&one, "heater", "off", "run 1");
	call_method(&one, "script", "stop");
	expect_result();
}

ZTEST(rpc, test_take_and_release_again)
{
	open_session(&one);
	/* Without a claim, this does nothing. */
	rpc_claim_release(script_claim);
	rpc_claim_take(script_claim, "first");
	expect_claim(&one, "first", "script");
	rpc_claim_take(script_claim, "second");
	expect_claim(&one, "second", "script");
	rpc_claim_release(script_claim);
	expect_no_claim(&one);
	call_method(&one, "heater", "off");
	expect_result();
}

ZTEST(rpc, test_long_reason)
{
	char reason[2 * CONFIG_RPC_REASON_SIZE];

	memset(reason, 'x', sizeof(reason) - 1);
	reason[sizeof(reason) - 1] = '\0';
	rpc_claim_take(script_claim, "%s", reason);
	reason[CONFIG_RPC_REASON_SIZE - 1] = '\0';
	open_session(&one);
	expect_busy(&one, "heater", "off", reason);
}

/* ---- A claim during a method ---- */

static K_SEM_DEFINE(method_runs, 0, 1);
static K_SEM_DEFINE(method_ends, 0, 1);
static K_SEM_DEFINE(claimed, 0, 1);

static K_THREAD_STACK_DEFINE(claimer_stack, 2048 + CONFIG_TEST_EXTRA_STACK_SIZE);
static struct k_thread claimer;

/* A real method must not do this. */
static void wait_in_method(void)
{
	k_sem_give(&method_runs);
	(void)k_sem_take(&method_ends, K_SECONDS(5));
}

static void take_claim(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	(void)k_sem_take(&method_runs, K_SECONDS(5));
	rpc_claim_take(script_claim, "script");
	k_sem_give(&claimed);
	/* The method is over. */
	k_sleep(SOON);
}

static void check_not_claimed(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	zassert_equal(k_sem_count_get(&claimed), 0, "The claim came in the middle of a method");
	k_sem_give(&method_ends);
}

static K_TIMER_DEFINE(method_timer, check_not_claimed, NULL);

ZTEST(rpc, test_claim_waits_for_a_method)
{
	k_sem_reset(&method_runs);
	k_sem_reset(&method_ends);
	k_sem_reset(&claimed);
	services.off_hook = wait_in_method;
	open_session(&one);

	k_thread_create(&claimer, claimer_stack, K_THREAD_STACK_SIZEOF(claimer_stack), take_claim,
			NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	k_timer_start(&method_timer, SOON, K_NO_WAIT);
	call_method(&one, "heater", "off");
	expect_result();
	zassert_ok(k_sem_take(&claimed, SOON));
	zassert_ok(k_thread_join(&claimer, K_SECONDS(5)));

	expect_claim(&one, "script", "script");
	expect_busy(&one, "heater", "off", "script");
}

/* The next mutex that the service locks calls this function before. */
static void (*lock_hook)(void);

int __real_z_impl_k_mutex_lock(struct k_mutex *mutex, k_timeout_t timeout);
int __wrap_z_impl_k_mutex_lock(struct k_mutex *mutex, k_timeout_t timeout);

int __wrap_z_impl_k_mutex_lock(struct k_mutex *mutex, k_timeout_t timeout)
{
	void (*hook)(void) = lock_hook;

	if (hook != NULL &&
	    k_thread_priority_get(k_current_get()) == K_PRIO_PREEMPT(CONFIG_RPC_THREAD_PRIORITY)) {
		lock_hook = NULL;
		hook();
	}

	return __real_z_impl_k_mutex_lock(mutex, timeout);
}

static bool claimed_at_once;

/* The claimer has a higher priority, so that it runs now. */
static void let_claimer_run(void)
{
	k_sem_give(&method_runs);
	claimed_at_once = k_sem_count_get(&claimed) != 0;
}

/* The claim starts when the service already has the call, but did not run the method. */
ZTEST(rpc, test_claim_just_before_a_method)
{
	k_sem_reset(&method_runs);
	k_sem_reset(&claimed);
	open_session(&one);

	k_thread_create(&claimer, claimer_stack, K_THREAD_STACK_SIZEOF(claimer_stack), take_claim,
			NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	lock_hook = let_claimer_run;
	call_method(&one, "heater", "off");
	expect_error(RPC_ERROR_BUSY, NULL);
	zassert_true(claimed_at_once);
	zassert_equal(services.runs, 0);
	zassert_ok(k_thread_join(&claimer, K_SECONDS(5)));
}

/* The service has seen that there is no claim. Now it reads the parameters. */
ZTEST(rpc, test_claim_waits_for_the_parameters)
{
	k_sem_reset(&method_runs);
	k_sem_reset(&claimed);
	open_session(&one);

	k_thread_create(&claimer, claimer_stack, K_THREAD_STACK_SIZEOF(claimer_stack), take_claim,
			NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	services.limits_hook = let_claimer_run;
	call_with(&one, "heater", "set", REAL("target", 37));
	expect_result();
	zassert_false(claimed_at_once, "The claim came between the check and the method");
	services.limits_hook = NULL;
	zassert_ok(k_sem_take(&claimed, SOON));
	zassert_ok(k_thread_join(&claimer, K_SECONDS(5)));
}

static bool blocked[2];

static void wait_in_listener(void)
{
	blocked[0] = rpc_claim_blocks(RPC_GROUP(heater));
	wait_in_method();
	blocked[1] = rpc_claim_blocks(RPC_GROUP(heater));
}

/* A listener can switch something off, because no script starts at this time. */
ZTEST(rpc, test_claim_waits_for_a_listener)
{
	k_sem_reset(&method_runs);
	k_sem_reset(&method_ends);
	k_sem_reset(&claimed);
	listener_hook = wait_in_listener;
	open_session(&one);

	k_thread_create(&claimer, claimer_stack, K_THREAD_STACK_SIZEOF(claimer_stack), take_claim,
			NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	k_timer_start(&method_timer, SOON, K_NO_WAIT);
	open_session(&one);
	listener_hook = NULL;
	zassert_ok(k_sem_take(&claimed, SOON));
	zassert_ok(k_thread_join(&claimer, K_SECONDS(5)));

	zassert_false(blocked[0] || blocked[1]);
	zassert_true(rpc_claim_blocks(RPC_GROUP(heater)));
	zassert_false(rpc_claim_blocks(RPC_GROUP(script)));
	rpc_claim_release(script_claim);
	zassert_false(rpc_claim_blocks(RPC_GROUP(heater)));
}

/* A claim comes and goes all the time. No method must run while it is taken. */
static atomic_t is_taken;
static int bad_runs;

static void look_at_claim(void)
{
	bad_runs += atomic_get(&is_taken) != 0 ? 1 : 0;
	k_msleep(services.runs % 3 * 10);
	bad_runs += atomic_get(&is_taken) != 0 ? 1 : 0;
}

static void take_and_release(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	for (int i = 0; i < 100; i++) {
		rpc_claim_take(script_claim, "run %d", i);
		atomic_set(&is_taken, 1);
		k_msleep(i % 4 * 10);
		atomic_set(&is_taken, 0);
		rpc_claim_release(script_claim);
		k_msleep(i % 5 * 10);
	}
}

ZTEST(rpc, test_claims_during_many_calls)
{
	int results = 0;
	int busy = 0;

	bad_runs = 0;
	services.off_hook = look_at_claim;
	open_session(&one);
	k_thread_create(&claimer, claimer_stack, K_THREAD_STACK_SIZEOF(claimer_stack),
			take_and_release, NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	while (k_thread_join(&claimer, K_NO_WAIT) != 0) {
		call_method(&one, "heater", "off");
		while (answer.from_device_choice == from_device_event_m_c) {
			zassert_true(read_answer(&one, K_NO_WAIT));
		}
		if (answer.from_device_choice == from_device_result_m_c) {
			results++;
		} else {
			expect_error(RPC_ERROR_BUSY, NULL);
			busy++;
		}
		k_msleep(10);
		while (read_answer(&one, K_NO_WAIT)) {
		}
	}
	zassert_equal(bad_runs, 0);
	zassert_equal(services.runs, results);
	zassert_true(results > 10 && busy > 10, "%d results, %d busy", results, busy);
}

static void claim_now(void)
{
	rpc_claim_take(script_claim, "from here");
}

/* The method that takes the claim is the only one that runs. So there is nothing to wait for. */
ZTEST(rpc, test_claim_in_a_method)
{
	services.off_hook = claim_now;
	open_session(&one);
	call_method(&one, "heater", "off");
	expect_result();
	expect_claim(&one, "from here", "script");
	services.off_hook = NULL;
	expect_busy(&one, "heater", "off", "from here");
}

ZTEST(rpc, test_claim_in_a_listener)
{
	listener_hook = claim_now;
	open_session(&one);
	open_session(&one);
	zassert_equal(answer.from_device_hello_m.map_claim_choice, map_claim_claim_m_c);
	expect_busy(&one, "heater", "off", "from here");
}
