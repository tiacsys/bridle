/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <math.h>
#include <string.h>

#include <zephyr/sys/printk.h>

#include "services.h"

struct services services;

static void count_run(void)
{
	services.runs++;
	services.thread = k_current_get();
}

/* ---- A heater: the example of the documentation, with a method that needs nothing ---- */

RPC_GROUP_DEFINE(heater, "Keeps the block at a temperature");

struct target {
	float target;
};

struct state {
	float temperature;
	float target;
	bool on;
	const char *fault;
};

/* A real service asks the devicetree. */
static struct rpc_limits target_limits(void)
{
	if (services.limits_hook != NULL) {
		services.limits_hook();
	}

	/* A float has no exact value for these numbers. */
	return (struct rpc_limits){4.1, 95.3};
}

static int set(struct rpc_call *call, const struct target *params, struct rpc_none *result)
{
	ARG_UNUSED(result);

	count_run();
	/* Something that only the service itself can know */
	if (params->target == 66.0f) {
		return rpc_fail(call, RPC_ERROR_FAILED, NULL, "The sensor is broken");
	}
	services.target = params->target;
	services.on = true;

	return 0;
}

static int off(struct rpc_call *call, const struct rpc_none *params, struct rpc_none *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);
	ARG_UNUSED(result);

	count_run();
	if (services.off_hook != NULL) {
		services.off_hook();
	}
	services.on = false;

	return services.off_result;
}

static int state(struct rpc_call *call, const struct rpc_none *params, struct state *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);

	count_run();
	result->temperature = 21.5f;
	/* There is no target now. */
	result->target = services.on ? services.target : NAN;
	result->on = services.on;
	result->fault = NULL;

	return 0;
}

RPC_METHOD_DEFINE(heater, off, RPC_CONTROLS, "Switch the heater off", off, RPC_NO_PARAMS,
		  RPC_NO_RESULT);
RPC_METHOD_DEFINE(heater, set, RPC_CONTROLS, "Set the target and switch the heater on", set,
		  RPC_PARAMS(struct target, RPC_PARAM(target, "°C", RPC_LIMITS_FROM(target_limits),
						      RPC_REQUIRED, "Temperature to hold")),
		  RPC_NO_RESULT);
RPC_METHOD_DEFINE(heater, state, RPC_READS, "Read the state", state, RPC_NO_PARAMS,
		  RPC_RESULT(struct state, RPC_FIELD(temperature, "°C", "Measured temperature"),
			     RPC_FIELD(target, "°C", "Target, or no value"),
			     RPC_FIELD(on, "", "The heater holds the target"),
			     RPC_FIELD(fault, "", "Fault, or no value")));

/* ---- Scripts: values without a description, and data ---- */

RPC_GROUP_DEFINE(script, "Runs scripts");

struct start {
	char name[16];
	struct rpc_values values;
};

struct run {
	uint32_t run;
};

static void append(const struct rpc_value *value)
{
	size_t used = strlen(services.values);
	char *end = &services.values[used];
	size_t space = sizeof(services.values) - used;

	switch (value->type) {
	case RPC_VALUE_BOOL:
		snprintk(end, space, "%s=%s ", value->name, value->boolean ? "true" : "false");
		break;
	case RPC_VALUE_INTEGER:
		snprintk(end, space, "%s=%d ", value->name, (int)value->integer);
		break;
	case RPC_VALUE_REAL:
		snprintk(end, space, "%s=%d/1000 ", value->name, (int)(value->real * 1000));
		break;
	case RPC_VALUE_TEXT:
		snprintk(end, space, "%s=%s ", value->name, value->text);
		break;
	}
}

static int start(struct rpc_call *call, const struct start *params, struct run *result)
{
	count_run();
	if (strcmp(params->name, "assay") != 0) {
		return rpc_fail(call, RPC_ERROR_NOT_FOUND, "name", "There is no script %s",
				params->name);
	}

	services.values[0] = '\0';
	for (size_t i = 0; i < params->values.count; i++) {
		append(&params->values.items[i]);
	}
	result->run = ++services.run;

	return 0;
}

static int stop(struct rpc_call *call, const struct rpc_none *params, struct rpc_none *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);
	ARG_UNUSED(result);

	count_run();
	services.stops++;

	return 0;
}

struct part {
	uint32_t offset;
	struct rpc_bytes data;
};

static int write(struct rpc_call *call, const struct part *params, struct rpc_none *result)
{
	ARG_UNUSED(result);

	count_run();
	if (params->offset != services.written) {
		return rpc_fail(call, RPC_ERROR_BAD_STATE, "offset", "The next offset is %u",
				(unsigned int)services.written);
	}
	services.written += params->data.size;

	return 0;
}

RPC_METHOD_DEFINE(script, start, RPC_CONTROLS, "Start a script", start,
		  RPC_PARAMS(struct start,
			     RPC_PARAM(name, "", RPC_NO_LIMITS, RPC_REQUIRED, "Name of the script"),
			     RPC_PARAM(values, "", RPC_NO_LIMITS, RPC_DEFAULT_EMPTY,
				       "Values for the parameters of the script")),
		  RPC_RESULT(struct run, RPC_FIELD(run, "", "Number of the run")));
RPC_METHOD_DEFINE(script, stop, RPC_ALWAYS, "Stop the script", stop, RPC_NO_PARAMS, RPC_NO_RESULT);
RPC_METHOD_DEFINE(
	script, write, RPC_CONTROLS, "Send a part of a script", write,
	RPC_PARAMS(struct part,
		   RPC_PARAM(offset, "bytes", RPC_NO_LIMITS, RPC_REQUIRED, "Place of the part"),
		   RPC_PARAM(data, "", RPC_LIMITS(1, 64), RPC_REQUIRED, "The bytes of the part")),
	RPC_NO_RESULT);

/* ---- All types: the result has the same values as the parameters ---- */

RPC_GROUP_DEFINE(types, "All types of values");

struct all {
	bool flag;
	int32_t i32;
	uint32_t u32;
	int64_t i64;
	float f32;
	const char *text;
	char array[8];
	struct rpc_bytes bytes;
};

static double rate_default(void)
{
	return 0.5;
}

static int echo(struct rpc_call *call, const struct all *params, struct all *result)
{
	ARG_UNUSED(call);

	count_run();
	/* The answer replaces the message that has the text and the bytes. */
	static char text[32];
	static uint8_t bytes[32];

	*result = *params;
	strncpy(text, params->text, sizeof(text) - 1);
	result->text = text;
	memcpy(bytes, params->bytes.data, MIN(params->bytes.size, sizeof(bytes)));
	result->bytes.data = bytes;

	return 0;
}

struct large {
	struct rpc_bytes bytes;
};

/* The result does not fit into a message. */
static int large(struct rpc_call *call, const struct rpc_none *params, struct large *result)
{
	static const uint8_t bytes[CONFIG_RPC_MESSAGE_SIZE];

	ARG_UNUSED(call);
	ARG_UNUSED(params);

	count_run();
	result->bytes.data = bytes;
	result->bytes.size = sizeof(bytes);

	return 0;
}

RPC_METHOD_DEFINE(
	types, echo, RPC_READS, "Return the parameters", echo,
	RPC_PARAMS(struct all, RPC_PARAM(flag, "", RPC_NO_LIMITS, RPC_DEFAULT(true), "A switch"),
		   RPC_PARAM(i32, "ms", RPC_LIMITS(-5, 5), RPC_DEFAULT(-1), "32 bits"),
		   RPC_PARAM(u32, "", RPC_NO_LIMITS, RPC_DEFAULT(4294967295), "32 bits"),
		   RPC_PARAM(i64, "", RPC_NO_LIMITS, RPC_DEFAULT(0), "64 bits"),
		   RPC_PARAM(f32, "ml/s", RPC_LIMITS(0, 2.5), RPC_DEFAULT_FROM(rate_default),
			     "Real"),
		   RPC_PARAM(text, "", RPC_LIMITS(0, 20), RPC_DEFAULT_TEXT("none"), "Text"),
		   RPC_PARAM(array, "", RPC_NO_LIMITS, RPC_DEFAULT_TEXT(""), "Short text"),
		   RPC_PARAM(bytes, "", RPC_LIMITS(0, 32), RPC_DEFAULT_EMPTY, "Bytes")),
	RPC_RESULT(struct all, RPC_FIELD(flag, "", "A switch"), RPC_FIELD(i32, "ms", "32 bits"),
		   RPC_FIELD(u32, "", "32 bits"), RPC_FIELD(i64, "", "64 bits"),
		   RPC_FIELD(f32, "ml/s", "Real"), RPC_FIELD(text, "", "Text"),
		   RPC_FIELD(array, "", "Short text"), RPC_FIELD(bytes, "", "Bytes")));
RPC_METHOD_DEFINE(types, large, RPC_READS, "Return too much", large, RPC_NO_PARAMS,
		  RPC_RESULT(struct large, RPC_FIELD(bytes, "", "Too many bytes")));

struct wide {
	float real;
	int32_t below;
	int32_t above;
};

static struct rpc_limits below_limits(void)
{
	return (struct rpc_limits){-9.5, -0.5};
}

static struct rpc_limits above_limits(void)
{
	return (struct rpc_limits){0.5, 9.5};
}

/* The fault stays empty, because the service clears the result before. */
static int wide(struct rpc_call *call, const struct wide *params, struct state *result)
{
	ARG_UNUSED(call);

	count_run();
	result->target = params->real;

	return 0;
}

/*
 * The description of this method does not fit into a message. So it is not in the examples, and can
 * have parameters for tests.
 */
#define X10(_text) _text _text _text _text _text _text _text _text _text _text
#define LONG_HELP  "Too long. " X10(X10("0123456789"))

RPC_METHOD_DEFINE(types, wide, RPC_READS, LONG_HELP, wide,
		  RPC_PARAMS(struct wide,
			     RPC_PARAM(real, "", RPC_NO_LIMITS, RPC_DEFAULT(0), "No limits"),
			     RPC_PARAM(below, "", RPC_LIMITS_FROM(below_limits), RPC_DEFAULT(-1),
				       "Fractions below 0"),
			     RPC_PARAM(above, "", RPC_LIMITS_FROM(above_limits), RPC_DEFAULT(1),
				       "Fractions above 0")),
		  RPC_RESULT(struct state, RPC_FIELD(temperature, "°C", "Measured temperature"),
			     RPC_FIELD(target, "°C", "Target, or no value"),
			     RPC_FIELD(on, "", "The heater holds the target"),
			     RPC_FIELD(fault, "", "Fault, or no value")));
