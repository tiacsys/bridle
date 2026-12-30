/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Offers the functions of the fan to a client. */

#include <bridle/rpc/rpc.h>

#include "fan.h"

RPC_GROUP_DEFINE(fan, "Cools the device");

struct speed {
	uint32_t speed;
};

static int set(struct rpc_call *call, const struct speed *params, struct rpc_none *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(result);

	return fan_set(params->speed);
}

RPC_METHOD_DEFINE(fan, set, RPC_CONTROLS, "Start the fan or change its speed", set,
		  RPC_PARAMS(struct speed,
			     RPC_PARAM(speed, "%", RPC_LIMITS(FAN_MIN_PERCENT, FAN_MAX_PERCENT),
				       RPC_DEFAULT(FAN_MAX_PERCENT), "Speed of the fan")),
		  RPC_NO_RESULT);

static int stop(struct rpc_call *call, const struct rpc_none *params, struct rpc_none *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);
	ARG_UNUSED(result);

	fan_stop();

	return 0;
}

RPC_METHOD_DEFINE(fan, stop, RPC_CONTROLS, "Stop the fan", stop, RPC_NO_PARAMS, RPC_NO_RESULT);

static int state(struct rpc_call *call, const struct rpc_none *params, struct speed *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);

	result->speed = fan_get();

	return 0;
}

RPC_METHOD_DEFINE(fan, state, RPC_READS, "Read the speed", state, RPC_NO_PARAMS,
		  RPC_RESULT(struct speed, RPC_FIELD(speed, "%", "Speed, or 0 if the fan is off")));

/* Without a client, nobody watches the fan. */
static void client_gone(enum rpc_end end)
{
	ARG_UNUSED(end);

	if (!rpc_claim_blocks(RPC_GROUP(fan))) {
		fan_stop();
	}
}

RPC_LISTENER_DEFINE(fan_client_gone, client_gone);
