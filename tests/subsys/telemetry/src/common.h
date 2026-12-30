/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TESTS_SUBSYS_TELEMETRY_COMMON_H_
#define TESTS_SUBSYS_TELEMETRY_COMMON_H_

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/telemetry/telemetry.h>

/* zcbor made this decoder from the schema, see README.rst. */
#include <telemetry_decode.h>

/* 3 channels, 10 Hz */
extern const struct telemetry_group temperature;
/* 1 channel, 50 Hz */
extern const struct telemetry_group position;
/* 4 channels, 100 Hz */
extern const struct telemetry_group adc;

#define TEMPERATURE_PERIOD 100000
#define POSITION_PERIOD    20000
#define ADC_PERIOD         10000

/* Number of samples of the group adc in a block */
#define ADC_BLOCK (CONFIG_TELEMETRY_BLOCK_SIZE / sizeof(struct adc_sample))

struct adc_sample {
	int16_t raw[4];
};

extern const struct telemetry_state heater_state;
extern const struct telemetry_state pump_state;

/* The reader of the current test and its last message */
extern struct telemetry_reader reader;
extern struct message_r message;

/* The number of a group in the messages */
uint32_t group_index(const struct telemetry_group *group);

/* Make samples: each value is the number of the sample. */
void report_adc(uint64_t at, int first, size_t count);

/* Open the reader and skip the hello message. */
void open_reader(void);

/* Read a message and compare it with the schema. Return the result of telemetry_read(). */
int read_message(k_timeout_t timeout);

/* Read a message that must be there now. */
void expect_block(const struct telemetry_group *group, uint64_t at, int first, size_t count);
void expect_event(uint64_t at, const char *source, const char *kind);
void expect_lost(const struct telemetry_group *group, uint64_t first, uint64_t last,
		 uint32_t count);
void expect_nothing(void);

/* The polled groups give no more values, so that other tests see only their own data. */
void polled_off(void);

/* Compare a string of the decoder. */
bool same(const struct zcbor_string *string, const char *text);

#endif /* TESTS_SUBSYS_TELEMETRY_COMMON_H_ */
