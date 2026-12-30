/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Between the messages and the structures of the methods */

#ifndef SUBSYS_RPC_RPC_MESSAGE_H_
#define SUBSYS_RPC_RPC_MESSAGE_H_

#include <bridle/rpc/rpc.h>

#include "rpc_cbor.h"

/* The error of a call. The code is 0 as long as there is no error. */
struct rpc_call {
	int error;
	/* Name of the wrong parameter, without a zero at the end, or NULL */
	const char *wrong;
	size_t wrong_size;
	char text[CONFIG_RPC_ERROR_TEXT_SIZE];
};

/*
 * Read the parameters of a call into the structure of the method, and add the default values. All
 * of the message must have passed rpc_cbor_skip(). Return false after rpc_fail().
 */
bool rpc_read_params(struct rpc_call *call, const struct rpc_method *method,
		     struct rpc_cbor_reader *reader, size_t count, uint8_t *params);

/* Write the map of a result. */
void rpc_write_result(struct rpc_cbor_writer *writer, const struct rpc_method *method,
		      const uint8_t *result);

/* Write an item of the description. The method is NULL for the group itself. */
void rpc_write_item(struct rpc_cbor_writer *writer, const struct rpc_group *group,
		    const struct rpc_method *method);

/* Report faults that the build cannot find, for example a default outside of the limits. */
void rpc_check_method(const struct rpc_method *method);

#endif /* SUBSYS_RPC_RPC_MESSAGE_H_ */
