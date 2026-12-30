/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The text of the values for the record and the telemetry */

#include <zephyr/ztest.h>

#include <bridle/script/script.h>

#include "script_backend.h"

/* A number must give the same number again, with the type of the numbers of Lua. */
ZTEST(script, test_params_format_digits)
{
	const struct script_param values[] = {
		script_param_number("a", (double)0.1f),
		script_param_number("b", 0.5),
		script_param_number("c", 3),
	};
	char text[80];

	script_params_format(values, ARRAY_SIZE(values), text, sizeof(text));
	zassert_str_equal(text,
			  IS_ENABLED(CONFIG_LUA_FLOAT_64BIT) ? "a=0.10000000149011612 b=0.5 c=3.0"
							     : "a=0.1 b=0.5 c=3.0",
			  "%s", text);
}
