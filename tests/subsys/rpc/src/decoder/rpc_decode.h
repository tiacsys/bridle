/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * zcbor made this file, do not edit it. The command, in this folder:
 *
 * python3 ../../../../../../modules/lib/zcbor/zcbor/zcbor.py code --decode
 * --cddl ../../../../../subsys/rpc/rpc.cddl
 * --entry-types from_device item --default-max-qty 8 --default-bit-size 64
 * --output-c rpc_decode.c --output-h rpc_decode.h
 * --output-h-types rpc_decode_types.h --file-header "$(cat header.txt)"
 *
 * Generated using zcbor version 0.9.1
 * https://github.com/NordicSemiconductor/zcbor
 * Generated with a --default-max-qty of 8
 */

#ifndef RPC_DECODE_H__
#define RPC_DECODE_H__

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "rpc_decode_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#if DEFAULT_MAX_QTY != 8
#error "The type file was generated with a different default_max_qty than this file"
#endif

int cbor_decode_from_device(const uint8_t *payload, size_t payload_len,
			    struct from_device_r *result, size_t *payload_len_out);

int cbor_decode_item(const uint8_t *payload, size_t payload_len, struct item_r *result,
		     size_t *payload_len_out);

#ifdef __cplusplus
}
#endif

#endif /* RPC_DECODE_H__ */
