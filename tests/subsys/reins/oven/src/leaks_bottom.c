/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * This file is a part of the simulator and not of the firmware. The address sanitizer only
 * finds this function there.
 */

const char *__lsan_default_suppressions(void)
{
	/* SDL does not release everything at the end. This is not a mistake of the oven. */
	return "leak:libSDL";
}
