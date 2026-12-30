/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The values of the parameters of a run. This file knows nothing about the language. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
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

/* The list that script_params_format() writes */
struct text {
	char *buffer;
	size_t size;
	size_t used;
	/* The end of the last part that leaves space for "..." */
	size_t mark;
	bool cut;
};

/* Add a part that must not be cut, for example a character or an escape. */
static void add(struct text *text, const char *part, size_t length)
{
	if (text->cut || length >= text->size - text->used) {
		text->cut = true;
		return;
	}
	memcpy(&text->buffer[text->used], part, length);
	text->used += length;
	if (text->used + sizeof("...") <= text->size) {
		text->mark = text->used;
	}
}

static void add_quoted(struct text *text, const char *data, size_t length)
{
	size_t i = 0;

	add(text, "\"", 1);
	while (i < length && !text->cut) {
		uint8_t c = data[i];
		char escape[sizeof("\\xff")];
		size_t count = 1;

		if (c == '"' || c == '\\') {
			snprintf(escape, sizeof(escape), "\\%c", c);
		} else if (c == '\n' || c == '\r' || c == '\t') {
			snprintf(escape, sizeof(escape), "\\%c",
				 c == '\n' ? 'n' : (c == '\r' ? 'r' : 't'));
		} else if (c < ' ' || c == 0x7f) {
			snprintf(escape, sizeof(escape), "\\x%02x", c);
		} else {
			/* A character of UTF-8 has up to three more bytes 10xxxxxx. */
			while (count < 4 && i + count < length &&
			       (data[i + count] & 0xc0) == 0x80) {
				count++;
			}
			add(text, &data[i], count);
			i += count;
			continue;
		}
		add(text, escape, strlen(escape));
		i++;
	}
	add(text, "\"", 1);
}

/*
 * The shortest text that gives the same number again. The digits depend on the type of
 * the numbers of Lua.
 */
static void add_number(struct text *text, double number)
{
	bool wide = IS_ENABLED(CONFIG_LUA_FLOAT_64BIT);
	char digits[32];

	snprintf(digits, sizeof(digits), "%.*g", wide ? 15 : 7, number);
	if (wide ? strtod(digits, NULL) != number : strtof(digits, NULL) != (float)number) {
		snprintf(digits, sizeof(digits), "%.*g", wide ? 17 : 9, number);
	}
	/* As Lua does: a number with a fraction never looks like a whole number. */
	if (digits[strspn(digits, "-0123456789")] == '\0') {
		strcat(digits, ".0");
	}
	add(text, digits, strlen(digits));
}

void script_params_format(const struct script_param *params, size_t count, char *buffer,
			  size_t size)
{
	struct text text = {.buffer = buffer, .size = size};

	for (size_t i = 0; i < count && !text.cut; i++) {
		const struct script_param *param = &params[i];
		char digits[24];

		if (i > 0) {
			add(&text, " ", 1);
		}
		add(&text, param->name, strlen(param->name));
		add(&text, "=", 1);
		switch (param->type) {
		case SCRIPT_PARAM_INTEGER:
			snprintf(digits, sizeof(digits), "%lld", (long long)param->integer);
			add(&text, digits, strlen(digits));
			break;
		case SCRIPT_PARAM_NUMBER:
			add_number(&text, param->number);
			break;
		case SCRIPT_PARAM_BOOLEAN:
			add(&text, param->boolean ? "true" : "false", param->boolean ? 4 : 5);
			break;
		default:
			add_quoted(&text, param->text, strlen(param->text));
			break;
		}
	}

	if (text.cut) {
		memcpy(&buffer[text.mark], "...", sizeof("...") - 1);
		text.used = text.mark + sizeof("...") - 1;
	}
	buffer[text.used] = '\0';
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
