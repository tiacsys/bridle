/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The values of the parameters of a run. This file knows nothing about the language. */

#include <errno.h>
#include <string.h>

#include <zephyr/sys/util.h>

#include <bridle/script/script.h>

#include "script_backend.h"

#ifdef CONFIG_SCRIPT_PARAMS

/* The values of the running script, and the names and texts that they point to */
static struct script_param values[CONFIG_SCRIPT_PARAMS_MAX];
static size_t value_count;
static char texts[CONFIG_SCRIPT_PARAMS_SIZE];

static bool has_text(enum script_param_type type)
{
	return type == SCRIPT_PARAM_TEXT || type == SCRIPT_PARAM_UNTYPED;
}

int script_params_check(const struct script_param *params, size_t count)
{
	size_t size = 0;

	if (count == 0) {
		return 0;
	}
	if (params == NULL) {
		return -EINVAL;
	}
	if (count > CONFIG_SCRIPT_PARAMS_MAX) {
		return -E2BIG;
	}

	for (size_t i = 0; i < count; i++) {
		const struct script_param *param = &params[i];
		const char *end;
		size_t length;

		if (param->name == NULL || param->name[0] == '\0' ||
		    param->type > SCRIPT_PARAM_UNTYPED) {
			return -EINVAL;
		}
		end = memchr(param->name, '\0', SCRIPT_PARAM_NAME_MAX + 1);
		if (end == NULL) {
			return -ENAMETOOLONG;
		}
		length = end - param->name;
		size += length + 1;
		if (has_text(param->type)) {
			if (param->text == NULL) {
				return -EINVAL;
			}
			end = memchr(param->text, '\0', sizeof(texts));
			if (end == NULL) {
				return -ENOSPC;
			}
			size += end - param->text + 1;
		}
		if (size > sizeof(texts)) {
			return -ENOSPC;
		}
	}

	return 0;
}

/* Copy a text into the buffer, and return the copy. */
static const char *keep(size_t *used, const char *data, size_t length)
{
	char *copy = &texts[*used];

	memcpy(copy, data, length);
	copy[length] = '\0';
	*used += length + 1;

	return copy;
}

void script_params_store(const struct script_param *params, size_t count)
{
	size_t used = 0;

	value_count = count;
	for (size_t i = 0; i < count; i++) {
		struct script_param *value = &values[i];

		*value = params[i];
		value->name = keep(&used, params[i].name, strlen(params[i].name));
		if (has_text(value->type)) {
			value->text = keep(&used, params[i].text, strlen(params[i].text));
		}
	}
}

const struct script_param *script_params_of_run(size_t *count)
{
	*count = value_count;

	return values;
}

void script_params_report(const struct script *script, const struct script_param *params,
			  size_t count)
{
	STRUCT_SECTION_FOREACH(script_listener, listener) {
		if (listener->params != NULL) {
			listener->params(script, params, count);
		}
	}
}

#else /* CONFIG_SCRIPT_PARAMS */

int script_params_check(const struct script_param *params, size_t count)
{
	ARG_UNUSED(params);

	return count == 0 ? 0 : -ENOTSUP;
}

void script_params_store(const struct script_param *params, size_t count)
{
	ARG_UNUSED(params);
	ARG_UNUSED(count);
}

#endif /* CONFIG_SCRIPT_PARAMS */
