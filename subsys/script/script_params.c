/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The values of the parameters of a run */

#include <errno.h>

#include <bridle/script/script.h>

int script_start_params(const struct script *script, const struct script_param *params,
			size_t count, uint32_t *number)
{
	ARG_UNUSED(script);
	ARG_UNUSED(params);
	ARG_UNUSED(count);
	ARG_UNUSED(number);

	return -ENOTSUP;
}
