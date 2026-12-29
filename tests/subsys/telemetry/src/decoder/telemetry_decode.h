/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * zcbor made this file, do not edit it. The command, in this folder:
 *
 * python3 ../../../../../../modules/lib/zcbor/zcbor/zcbor.py code --decode
 * --cddl ../../../../../subsys/telemetry/telemetry.cddl
 * --entry-types message --default-max-qty 8 --default-bit-size 64
 * --output-c telemetry_decode.c --output-h telemetry_decode.h
 * --output-h-types telemetry_decode_types.h --file-header "$(cat header.txt)"
 *
 * Generated using zcbor version 0.9.1
 * https://github.com/NordicSemiconductor/zcbor
 * Generated with a --default-max-qty of 8
 */

#ifndef TELEMETRY_DECODE_H__
#define TELEMETRY_DECODE_H__

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "telemetry_decode_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#if DEFAULT_MAX_QTY != 8
#error "The type file was generated with a different default_max_qty than this file"
#endif

int cbor_decode_message(const uint8_t *payload, size_t payload_len, struct message_r *result,
			size_t *payload_len_out);

#ifdef __cplusplus
}
#endif

#endif /* TELEMETRY_DECODE_H__ */
