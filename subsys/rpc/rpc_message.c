/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <math.h>
#include <string.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include "rpc_message.h"

LOG_MODULE_DECLARE(rpc, CONFIG_RPC_LOG_LEVEL);

/* The values of a parameter with the type "values" */
static struct rpc_value values[CONFIG_RPC_VALUES_MAX];
static size_t value_count;

/* ---- Limits and default values ---- */

/* Round the limits inward, so that both are possible values. They are inside of 64 bits. */
static void make_whole(struct rpc_limits *limits)
{
	int64_t min = (int64_t)limits->min;
	int64_t max = (int64_t)limits->max;

	limits->min = (double)min < limits->min ? min + 1 : min;
	limits->max = (double)max > limits->max ? max - 1 : max;
}

/* The limits of a parameter, also those of its type or of its array. Return false without limits.
 */
static bool get_limits(const struct rpc_param *param, struct rpc_limits *limits)
{
	uint8_t type = param->field.type;
	double array = param->field.array_size;

	if (type == Z_RPC_TYPE_VALUES) {
		/* The client cannot know this number from anywhere else. */
		*limits = (struct rpc_limits){0, CONFIG_RPC_VALUES_MAX};
		return true;
	}

	switch (param->limits_kind) {
	case Z_RPC_LIMITS_FIXED:
		*limits = param->limits;
		break;
	case Z_RPC_LIMITS_FUNCTION:
		*limits = param->get_limits();
		break;
	default:
		if (param->field.array_size == 0) {
			return false;
		}
		*limits = (struct rpc_limits){0, array - 1.0};
		break;
	}

	/* A function can return anything. Numbers that are not a number go away too. */
	limits->min = limits->min > Z_RPC_TYPE_MIN(type) ? limits->min : Z_RPC_TYPE_MIN(type);
	limits->max = limits->max < Z_RPC_TYPE_MAX(type, array) ? limits->max
								: Z_RPC_TYPE_MAX(type, array);
	if (type != Z_RPC_TYPE_F32) {
		make_whole(limits);
	}

	return true;
}

static bool is_inside(uint8_t type, double value, const struct rpc_limits *limits)
{
	if (type == Z_RPC_TYPE_F32) {
		return (float)value >= (float)limits->min && (float)value <= (float)limits->max;
	}

	return value >= limits->min && value <= limits->max;
}

/* The default value as a number. For a text, for bytes and for values, it is the length. */
static double get_default(const struct rpc_param *param)
{
	switch (param->default_kind) {
	case Z_RPC_DEFAULT_NUMBER:
		return param->default_number;
	case Z_RPC_DEFAULT_FUNCTION:
		return param->get_default();
	case Z_RPC_DEFAULT_TEXT:
		return strlen(param->default_text);
	default:
		return 0;
	}
}

/* A default value that is wrong does not count. Then the client must send the parameter. */
static bool has_default(const struct rpc_param *param)
{
	uint8_t type = param->field.type;
	struct rpc_limits limits;
	double number;

	if (param->default_kind == Z_RPC_DEFAULT_NONE) {
		return false;
	}
	number = get_default(param);
	if (!get_limits(param, &limits)) {
		limits.min = Z_RPC_TYPE_MIN(type);
		limits.max = Z_RPC_TYPE_MAX(type, 0);
	}

	return is_inside(type, number, &limits) &&
	       (type == Z_RPC_TYPE_F32 || (double)(int64_t)number == number);
}

void rpc_check_method(const struct rpc_method *method)
{
	const struct rpc_param *param;
	struct rpc_limits limits;

	for (size_t i = 0; i < method->param_count; i++) {
		param = &method->params[i];
		if (get_limits(param, &limits) && !(limits.min <= limits.max)) {
			LOG_ERR("%s.%s: no value of %s is possible", method->group->name,
				method->name, param->field.name);
		}
		if (param->default_kind != Z_RPC_DEFAULT_NONE && !has_default(param)) {
			LOG_ERR("%s.%s: the default of %s is wrong", method->group->name,
				method->name, param->field.name);
		}
	}
}

/* ---- Parameters ---- */

static bool fail(struct rpc_call *call, enum rpc_error error, const char *wrong, size_t size,
		 const char *text)
{
	(void)rpc_fail(call, error, NULL, "%s", text);
	call->wrong = wrong;
	call->wrong_size = size;

	return false;
}

static bool wrong_param(struct rpc_call *call, const struct rpc_param *param, const char *text)
{
	return fail(call, RPC_ERROR_BAD_PARAM, param->field.name, strlen(param->field.name), text);
}

static bool out_of_range(struct rpc_call *call, const struct rpc_param *param)
{
	return fail(call, RPC_ERROR_OUT_OF_RANGE, param->field.name, strlen(param->field.name),
		    "The value is outside of the limits");
}

static bool check_limits(struct rpc_call *call, const struct rpc_param *param, double value)
{
	struct rpc_limits limits;

	return !get_limits(param, &limits) || is_inside(param->field.type, value, &limits) ||
	       out_of_range(call, param);
}

static bool read_integer(struct rpc_call *call, const struct rpc_param *param,
			 const struct rpc_cbor_item *item, uint8_t *member)
{
	struct rpc_limits limits;

	if (item->type == RPC_CBOR_HUGE) {
		return out_of_range(call, param);
	}
	if (item->type != RPC_CBOR_INTEGER) {
		return wrong_param(call, param, "This is not an integer");
	}

	/* The limits are never so large that a double has no exact value for them. */
	if (get_limits(param, &limits) &&
	    !IN_RANGE(item->integer, (int64_t)limits.min, (int64_t)limits.max)) {
		return out_of_range(call, param);
	}
	switch (param->field.type) {
	case Z_RPC_TYPE_I32:
		if (!IN_RANGE(item->integer, INT32_MIN, INT32_MAX)) {
			return out_of_range(call, param);
		}
		*(int32_t *)member = (int32_t)item->integer;
		return true;
	case Z_RPC_TYPE_U32:
		if (!IN_RANGE(item->integer, 0, UINT32_MAX)) {
			return out_of_range(call, param);
		}
		*(uint32_t *)member = (uint32_t)item->integer;
		return true;
	default:
		*(int64_t *)member = item->integer;
		return true;
	}
}

static bool read_float(struct rpc_call *call, const struct rpc_param *param,
		       const struct rpc_cbor_item *item, uint8_t *member)
{
	double value;

	switch (item->type) {
	case RPC_CBOR_HUGE:
		return out_of_range(call, param);
	case RPC_CBOR_INTEGER:
		value = (double)item->integer;
		break;
	case RPC_CBOR_REAL:
		value = item->real;
		break;
	default:
		return wrong_param(call, param, "This is not a number");
	}
	if (isnan(value)) {
		return wrong_param(call, param, "This is not a number");
	}
	if (!isfinite((float)value)) {
		return out_of_range(call, param);
	}
	*(float *)member = (float)value;

	return check_limits(call, param, value);
}

static bool read_text(struct rpc_call *call, const struct rpc_param *param,
		      struct rpc_cbor_item *item, uint8_t *member)
{
	const char *text;

	if (item->type != RPC_CBOR_TEXT || !rpc_cbor_is_text(item)) {
		return wrong_param(call, param, "This is not a text");
	}
	if (!check_limits(call, param, item->size)) {
		return false;
	}
	text = rpc_cbor_terminate(item);
	if (param->field.array_size > 0) {
		/* The limits include the size of the array. */
		memcpy(member, text, item->size + 1);
	} else {
		*(const char **)member = text;
	}

	return true;
}

static bool read_bytes(struct rpc_call *call, const struct rpc_param *param,
		       const struct rpc_cbor_item *item, uint8_t *member)
{
	if (item->type != RPC_CBOR_BYTES) {
		return wrong_param(call, param, "These are not bytes");
	}
	*(struct rpc_bytes *)member = (struct rpc_bytes){item->data, item->size};

	return check_limits(call, param, item->size);
}

static bool read_value(struct rpc_cbor_item *item, struct rpc_value *value)
{
	switch (item->type) {
	case RPC_CBOR_BOOL:
		value->type = RPC_VALUE_BOOL;
		value->boolean = item->boolean;
		return true;
	case RPC_CBOR_INTEGER:
		value->type = RPC_VALUE_INTEGER;
		value->integer = item->integer;
		return true;
	case RPC_CBOR_REAL:
		value->type = RPC_VALUE_REAL;
		value->real = item->real;
		return isfinite(value->real);
	case RPC_CBOR_TEXT:
		if (!rpc_cbor_is_text(item)) {
			return false;
		}
		value->type = RPC_VALUE_TEXT;
		value->text = rpc_cbor_terminate(item);
		return true;
	default:
		return false;
	}
}

static bool read_values(struct rpc_call *call, const struct rpc_param *param,
			struct rpc_cbor_reader *reader, const struct rpc_cbor_item *map,
			uint8_t *member)
{
	struct rpc_value *first = &values[value_count];
	struct rpc_cbor_item name;
	struct rpc_cbor_item item;

	if (map->type != RPC_CBOR_MAP) {
		return wrong_param(call, param, "These are not values with names");
	}
	if (map->size > ARRAY_SIZE(values) - value_count) {
		return fail(call, RPC_ERROR_OUT_OF_RANGE, param->field.name,
			    strlen(param->field.name),
			    "More than " STRINGIFY(CONFIG_RPC_VALUES_MAX) " values");
	}

	for (size_t i = 0; i < map->size; i++) {
		(void)rpc_cbor_read(reader, &name);
		if (name.type != RPC_CBOR_TEXT || !rpc_cbor_is_text(&name)) {
			return wrong_param(call, param, "The name of a value is not a text");
		}
		(void)rpc_cbor_read(reader, &item);
		first[i].name = rpc_cbor_terminate(&name);
		if (!read_value(&item, &first[i])) {
			return wrong_param(call, param, "A value has a type that is not possible");
		}
		for (size_t j = 0; j < i; j++) {
			if (strcmp(first[i].name, first[j].name) == 0) {
				return wrong_param(call, param, "Two values have the same name");
			}
		}
	}
	value_count += map->size;
	*(struct rpc_values *)member = (struct rpc_values){first, map->size};

	return true;
}

static bool read_param(struct rpc_call *call, const struct rpc_param *param,
		       struct rpc_cbor_reader *reader, uint8_t *member)
{
	struct rpc_cbor_item item;

	(void)rpc_cbor_read(reader, &item);
	switch (param->field.type) {
	case Z_RPC_TYPE_BOOL:
		if (item.type != RPC_CBOR_BOOL) {
			return wrong_param(call, param, "This is not true or false");
		}
		*(bool *)member = item.boolean;
		return true;
	case Z_RPC_TYPE_F32:
		return read_float(call, param, &item, member);
	case Z_RPC_TYPE_TEXT:
		return read_text(call, param, &item, member);
	case Z_RPC_TYPE_BYTES:
		return read_bytes(call, param, &item, member);
	case Z_RPC_TYPE_VALUES:
		return read_values(call, param, reader, &item, member);
	default:
		return read_integer(call, param, &item, member);
	}
}

static void set_default(const struct rpc_param *param, uint8_t *member)
{
	double number = get_default(param);

	switch (param->field.type) {
	case Z_RPC_TYPE_BOOL:
		*(bool *)member = number != 0.0;
		break;
	case Z_RPC_TYPE_I32:
		*(int32_t *)member = (int32_t)number;
		break;
	case Z_RPC_TYPE_U32:
		*(uint32_t *)member = (uint32_t)number;
		break;
	case Z_RPC_TYPE_I64:
		*(int64_t *)member = (int64_t)number;
		break;
	case Z_RPC_TYPE_F32:
		*(float *)member = (float)number;
		break;
	case Z_RPC_TYPE_TEXT:
		if (param->field.array_size > 0) {
			memcpy(member, param->default_text, (size_t)number + 1);
		} else {
			*(const char **)member = param->default_text;
		}
		break;
	case Z_RPC_TYPE_BYTES:
		*(struct rpc_bytes *)member = (struct rpc_bytes){(const uint8_t *)"", 0};
		break;
	default:
		*(struct rpc_values *)member = (struct rpc_values){values, 0};
		break;
	}
}

static int find_param(const struct rpc_method *method, const struct rpc_cbor_item *name)
{
	for (size_t i = 0; i < method->param_count; i++) {
		const char *other = method->params[i].field.name;

		if (strlen(other) == name->size && memcmp(other, name->data, name->size) == 0) {
			return i;
		}
	}

	return -1;
}

bool rpc_read_params(struct rpc_call *call, const struct rpc_method *method,
		     struct rpc_cbor_reader *reader, size_t count, uint8_t *params)
{
	const struct rpc_param *param;
	struct rpc_cbor_item name;
	uint32_t seen = 0;
	int index;

	value_count = 0;
	memset(params, 0, method->params_size);

	for (size_t i = 0; i < count; i++) {
		(void)rpc_cbor_read(reader, &name);
		index = find_param(method, &name);
		if (index < 0) {
			return fail(call, RPC_ERROR_BAD_PARAM, (const char *)name.data, name.size,
				    "Unknown parameter");
		}
		param = &method->params[index];
		if ((seen & BIT(index)) != 0) {
			return wrong_param(call, param, "The parameter comes two times");
		}
		seen |= BIT(index);
		if (!read_param(call, param, reader, &params[param->field.offset])) {
			return false;
		}
	}

	for (size_t i = 0; i < method->param_count; i++) {
		param = &method->params[i];
		if ((seen & BIT(i)) != 0) {
			continue;
		}
		if (!has_default(param)) {
			return wrong_param(call, param, "A parameter is missing");
		}
		set_default(param, &params[param->field.offset]);
	}

	return true;
}

/* ---- Results ---- */

static void write_text(struct rpc_cbor_writer *writer, const struct rpc_field *field,
		       const uint8_t *member)
{
	const char *text = (const char *)member;

	if (field->array_size > 0) {
		/* A method can fill the array without a zero at the end. */
		const char *end = memchr(text, '\0', field->array_size);

		rpc_cbor_put_text(writer, text, end != NULL ? end - text : field->array_size);
		return;
	}

	text = *(const char *const *)member;
	if (text == NULL) {
		rpc_cbor_put_null(writer);
	} else {
		rpc_cbor_put_string(writer, text);
	}
}

static void write_bytes(struct rpc_cbor_writer *writer, const uint8_t *member)
{
	const struct rpc_bytes *bytes = (const struct rpc_bytes *)member;

	rpc_cbor_put_bytes(writer, bytes->data, bytes->data != NULL ? bytes->size : 0);
}

void rpc_write_result(struct rpc_cbor_writer *writer, const struct rpc_method *method,
		      const uint8_t *result)
{
	rpc_cbor_put_map(writer, method->field_count);
	for (size_t i = 0; i < method->field_count; i++) {
		const struct rpc_field *field = &method->fields[i];
		const uint8_t *member = &result[field->offset];

		rpc_cbor_put_string(writer, field->name);
		switch (field->type) {
		case Z_RPC_TYPE_BOOL:
			rpc_cbor_put_bool(writer, *(const bool *)member);
			break;
		case Z_RPC_TYPE_I32:
			rpc_cbor_put_integer(writer, *(const int32_t *)member);
			break;
		case Z_RPC_TYPE_U32:
			rpc_cbor_put_integer(writer, *(const uint32_t *)member);
			break;
		case Z_RPC_TYPE_I64:
			rpc_cbor_put_integer(writer, *(const int64_t *)member);
			break;
		case Z_RPC_TYPE_F32:
			if (isnan(*(const float *)member)) {
				rpc_cbor_put_null(writer);
			} else {
				rpc_cbor_put_float(writer, *(const float *)member);
			}
			break;
		case Z_RPC_TYPE_TEXT:
			write_text(writer, field, member);
			break;
		default:
			write_bytes(writer, member);
			break;
		}
	}
}

/* ---- Description ---- */

static const char *const type_names[] = {
	[Z_RPC_TYPE_BOOL] = "bool",   [Z_RPC_TYPE_I32] = "i32",       [Z_RPC_TYPE_U32] = "u32",
	[Z_RPC_TYPE_I64] = "i64",     [Z_RPC_TYPE_F32] = "f32",       [Z_RPC_TYPE_TEXT] = "text",
	[Z_RPC_TYPE_BYTES] = "bytes", [Z_RPC_TYPE_VALUES] = "values",
};

static const char *const access_names[] = {
	[RPC_READS] = "reads",
	[RPC_CONTROLS] = "controls",
	[RPC_ALWAYS] = "always",
};

static void write_pair(struct rpc_cbor_writer *writer, const char *key, const char *text)
{
	rpc_cbor_put_string(writer, key);
	rpc_cbor_put_string(writer, text);
}

/* The first 4 keys of a parameter and of a field */
static void write_field(struct rpc_cbor_writer *writer, const struct rpc_field *field)
{
	write_pair(writer, "name", field->name);
	write_pair(writer, "type", type_names[field->type]);
	write_pair(writer, "unit", field->unit);
	write_pair(writer, "help", field->help);
}

static void write_number(struct rpc_cbor_writer *writer, const char *key, uint8_t type,
			 double number)
{
	rpc_cbor_put_string(writer, key);
	if (type == Z_RPC_TYPE_F32) {
		rpc_cbor_put_float(writer, (float)number);
	} else {
		rpc_cbor_put_integer(writer, (int64_t)number);
	}
}

static void write_default(struct rpc_cbor_writer *writer, const struct rpc_param *param)
{
	uint8_t type = param->field.type;
	double number = get_default(param);

	switch (type) {
	case Z_RPC_TYPE_BOOL:
		rpc_cbor_put_string(writer, "default");
		rpc_cbor_put_bool(writer, number != 0.0);
		break;
	case Z_RPC_TYPE_TEXT:
		write_pair(writer, "default", param->default_text);
		break;
	case Z_RPC_TYPE_BYTES:
		rpc_cbor_put_string(writer, "default");
		rpc_cbor_put_bytes(writer, NULL, 0);
		break;
	case Z_RPC_TYPE_VALUES:
		rpc_cbor_put_string(writer, "default");
		rpc_cbor_put_map(writer, 0);
		break;
	default:
		write_number(writer, "default", type, number);
		break;
	}
}

static void write_param(struct rpc_cbor_writer *writer, const struct rpc_param *param)
{
	struct rpc_limits limits;
	bool with_limits = get_limits(param, &limits);
	bool with_default = has_default(param);
	/* The limits of a text, of bytes and of values are lengths. */
	uint8_t type = param->field.type;

	rpc_cbor_put_map(writer, 4 + (with_limits ? 2 : 0) + (with_default ? 1 : 0));
	write_field(writer, &param->field);
	if (with_limits) {
		write_number(writer, "min", type, limits.min);
		write_number(writer, "max", type, limits.max);
	}
	if (with_default) {
		write_default(writer, param);
	}
}

void rpc_write_item(struct rpc_cbor_writer *writer, const struct rpc_group *group,
		    const struct rpc_method *method)
{
	if (method == NULL) {
		rpc_cbor_put_map(writer, 2);
		write_pair(writer, "group", group->name);
		write_pair(writer, "help", group->help);
		return;
	}

	rpc_cbor_put_map(writer, 5);
	write_pair(writer, "method", method->name);
	write_pair(writer, "access", access_names[method->access]);
	write_pair(writer, "help", method->help);
	rpc_cbor_put_string(writer, "params");
	rpc_cbor_put_list(writer, method->param_count);
	for (size_t i = 0; i < method->param_count; i++) {
		write_param(writer, &method->params[i]);
	}
	rpc_cbor_put_string(writer, "result");
	rpc_cbor_put_list(writer, method->field_count);
	for (size_t i = 0; i < method->field_count; i++) {
		rpc_cbor_put_map(writer, 4);
		write_field(writer, &method->fields[i]);
	}
}
