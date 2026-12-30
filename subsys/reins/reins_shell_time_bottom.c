/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <nsi_main.h>

#include "reins_shell_time_bottom.h"

void reins_shell_time_wait_bottom(void)
{
	struct pollfd input = {.fd = STDIN_FILENO, .events = POLLIN};
	int available = 0;
	int ret;

	do {
		ret = poll(&input, 1, -1);
	} while (ret < 0 && errno == EINTR);

	/*
	 * At the end of a file, there is input without any bytes, and /dev/null cannot even tell
	 * their number. Then nobody can send a command any more.
	 */
	if (ret < 0 || (input.revents & POLLIN) == 0 ||
	    ioctl(STDIN_FILENO, FIONREAD, &available) != 0 || available == 0) {
		nsi_exit(0);
	}
}
