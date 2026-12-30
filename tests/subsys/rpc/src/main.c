/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include "client.h"
#include "services.h"

/* Each test starts without a session. */
static void before_test(void *fixture)
{
	ARG_UNUSED(fixture);

	/* The end of the last session can call the hook. */
	listener_hook = NULL;
	rpc_claim_release(script_claim);
	rpc_claim_release(heater_claim);
	rpc_claim_release(start_claim);
	rpc_claim_release(free_claim);
	break_connection(&one);
	break_connection(&two);
	k_msleep(LOST_MS + LOST_MS / 3);

	memset(&services, 0, sizeof(services));
	atomic_clear(&lost_count);
	atomic_clear(&bye_count);
	last_id = 0;
}

ZTEST_SUITE(rpc, NULL, NULL, before_test, NULL, NULL);
