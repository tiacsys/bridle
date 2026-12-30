/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Record of each run of a script
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_SCRIPT_LOG_H_
#define BRIDLE_INCLUDE_BRIDLE_SCRIPT_LOG_H_

#include <stdbool.h>
#include <stdint.h>

#include <bridle/script/script.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Record of each run of a script
 * @defgroup script_log Record of runs
 * @ingroup script
 * @{
 */

/** @brief Maximum length of the name in a record */
#define SCRIPT_LOG_NAME_MAX  32
/** @brief Maximum length of the error message in a record */
#define SCRIPT_LOG_ERROR_MAX 60
/** @brief Maximum length of the values of the parameters in a record */
#ifdef CONFIG_SCRIPT_LOG_PARAMS_SIZE
#define SCRIPT_LOG_PARAMS_MAX CONFIG_SCRIPT_LOG_PARAMS_SIZE
#else
/* Without parameters or without the record */
#define SCRIPT_LOG_PARAMS_MAX 0
#endif

/**
 * @brief State of a recorded run
 *
 * The values up to SCRIPT_LOG_ABORTED are those of enum script_result. A new value comes at
 * the end, because the records keep the numbers.
 */
enum script_log_state {
	/** The script reached its end. */
	SCRIPT_LOG_DONE,
	/** The script had an error. */
	SCRIPT_LOG_FAILED,
	/** script_stop() ended the script. */
	SCRIPT_LOG_STOPPED,
	/** The script was aborted. */
	SCRIPT_LOG_ABORTED,
	/** The script runs. */
	SCRIPT_LOG_RUNNING,
	/** There is no end. For example, the device restarted during the run. */
	SCRIPT_LOG_NO_END,
	/** The values of the start did not fit, see SCRIPT_REFUSED. */
	SCRIPT_LOG_REFUSED,
};

/** @brief A recorded run */
struct script_log_record {
	/** Number of the run. The first run has the number 1. */
	uint32_t number;
	/** Number of the start of the device */
	uint32_t restart;
	/** Time from the start of the device to the start of the run, in milliseconds */
	uint64_t start_ms;
	/** Date of the start in seconds since 1970, or 0 if the clock was not set */
	uint32_t date;
	/** Duration in milliseconds, 0 without an end */
	uint32_t duration_ms;
	/** CRC-32 of the text of the script, or of its compiled form */
	uint32_t version;
	/** How the run ended */
	enum script_log_state state;
	/** The run was a prompt, see script_report::prompt. Only known after its end. */
	bool prompt;
	/** Name of the script. A longer name ends with "...". */
	char name[SCRIPT_LOG_NAME_MAX + 1];
	/** Message of the error, or empty. A longer message ends with "...". */
	char error[SCRIPT_LOG_ERROR_MAX + 1];
	/**
	 * Values of the parameters, or empty, for example volume=3 label="test 2". Texts are
	 * in quotes, with escapes as in C. A longer list ends with "...".
	 */
	char params[SCRIPT_LOG_PARAMS_MAX + 1];
};

/**
 * @brief Get the number of the last run
 *
 * The records of the last CONFIG_SCRIPT_LOG_RECORDS runs are there.
 *
 * @return the number, or 0 if there is no record
 */
uint32_t script_log_last(void);

/**
 * @brief Read a record
 *
 * @param number Number of the run
 * @param record The record
 * @retval 0 The record is in @p record.
 * @retval -ENOENT There is no record with this number.
 */
int script_log_read(uint32_t number, struct script_log_record *record);

/**
 * @brief Get the number of records that the engine could not write
 *
 * @return the number since the start of the device
 */
uint32_t script_log_lost(void);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_SCRIPT_LOG_H_ */
