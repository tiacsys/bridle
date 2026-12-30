/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The time of the simulator only goes on while a command of Reins runs.
 *
 * In the simulator, the time only moves when all threads wait. The thread below has the lowest
 * priority, so it runs when nothing else has to be done at the present time. There it stops the
 * whole process until the test program sends the next command. So the same commands always meet
 * the device at the same time, however fast the PC is.
 */

#include <zephyr/kernel.h>

#include "reins_internal.h"
#include "reins_shell_time_bottom.h"

#define STACK_SIZE 1024

static K_SEM_DEFINE(answered, 0, 1);

void reins_shell_time_stop(void)
{
	k_sem_give(&answered);
}

static void wait_for_commands(void *a, void *b, void *c)
{
	ARG_UNUSED(a);
	ARG_UNUSED(b);
	ARG_UNUSED(c);

	while (true) {
		reins_shell_time_wait_bottom();
		k_sem_take(&answered, K_FOREVER);
	}
}

K_THREAD_DEFINE(reins_shell_time, STACK_SIZE, wait_for_commands, NULL, NULL, NULL,
		K_LOWEST_APPLICATION_THREAD_PRIO, 0, 0);
