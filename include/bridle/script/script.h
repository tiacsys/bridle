/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API of the script engine
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_SCRIPT_SCRIPT_H_
#define BRIDLE_INCLUDE_BRIDLE_SCRIPT_SCRIPT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/iterable_sections.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run scripts on a device
 * @defgroup script Script engine
 * @ingroup services
 * @since 4.6
 * @version 0.1.0
 * @{
 */

/** @brief A script */
struct script {
	/** Name, also used in error messages */
	const char *name;
	/** Text of the script, or a compiled script */
	const char *text;
	/** Number of bytes in the text */
	size_t size;
};

/**
 * @brief Register a script
 *
 * The CMake function bridle_script() does this for a file.
 *
 * @param _id Name of the C variable
 * @param _name Name of the script, a string
 * @param _text Text of the script, a constant array
 * @param _size Number of bytes in the text
 */
#define SCRIPT_DEFINE(_id, _name, _text, _size)                                                    \
	const STRUCT_SECTION_ITERABLE(script, _id) = {                                             \
		.name = _name,                                                                     \
		.text = _text,                                                                     \
		.size = _size,                                                                     \
	}

/**
 * @brief The reason for the end of a script
 *
 * If several reasons apply, the order is: aborted, refused, failed, stopped. After a successful
 * script_stop() or script_abort(), the result is never @ref SCRIPT_DONE.
 */
enum script_result {
	/** The script reached its end. */
	SCRIPT_DONE,
	/** The script had an error. */
	SCRIPT_FAILED,
	/** script_stop() ended the script, or it came during teardown(). */
	SCRIPT_STOPPED,
	/** script_abort() or the time limit for teardown() ended the script. */
	SCRIPT_ABORTED,
	/**
	 * The values of the start do not fit the parameters of the script. setup() and main()
	 * did not run. An error in the declaration of a script is @ref SCRIPT_FAILED.
	 */
	SCRIPT_REFUSED,
};

/** @brief Memory use of a script in bytes */
struct script_heap {
	/** Size of the heap */
	size_t size;
	/** Current use */
	size_t used;
	/** Highest use since the start of the script */
	size_t peak;
};

/** @brief The part of a script that runs */
enum script_phase {
	/** The engine loads the script and runs the lines outside of all functions. */
	SCRIPT_PHASE_LOAD,
	/** The function setup() */
	SCRIPT_PHASE_SETUP,
	/** The function main() */
	SCRIPT_PHASE_MAIN,
	/** The function teardown() */
	SCRIPT_PHASE_TEARDOWN,
	/** The prompt of script_repl_start() */
	SCRIPT_PHASE_REPL,
};

/** @brief One of the functions that run side by side */
struct script_strand {
	/**
	 * Line number, 0 for a C function, or -1 for a compiled script without
	 * line numbers
	 */
	int line;
	/**
	 * Name of the function that waits, for example "sleep". NULL if the script
	 * calculates or if a C function runs. The text is always valid.
	 */
	const char *wait;
};

/** @brief Status of the running script */
struct script_status {
	/** Name of the script. A longer name ends after 31 characters. */
	char name[32];
	/** The part that runs */
	enum script_phase phase;
	/** script_stop() or script_abort() must still end this part. */
	bool ending;
	/** Number of functions that run side by side */
	size_t strand_count;
	/** Number of complete garbage collections since the start of the script */
	uint32_t collections;
	/**
	 * Longest time in microseconds that the garbage collector delayed the script. A
	 * step while the script waits counts only if it took longer than the wait, or if
	 * something happened during the step, see script_state_changed().
	 */
	uint32_t longest_pause_us;
};

/** @brief Report about the end of a script */
struct script_report {
	/** The script that ended */
	const struct script *script;
	/**
	 * The run was a prompt, see script_repl_start(). Then the script above is the one that
	 * the prompt loaded. Without such a script, it is one with the name "repl" and no text.
	 */
	bool prompt;
	/** Reason for the end */
	enum script_result result;
	/** Message of the first error, or an empty string */
	const char *message;
	/** Duration of the run in milliseconds */
	uint32_t duration_ms;
	/** Uptime at the end of the run in ticks. The listeners get the report later. */
	int64_t end_ticks;
	/** Memory use of the run */
	struct script_heap heap;
};

/** @brief Maximum length of the name of a parameter in bytes */
#define SCRIPT_PARAM_NAME_MAX 32

/** @brief The type of the value of a parameter */
enum script_param_type {
	/** true or false */
	SCRIPT_PARAM_BOOLEAN,
	/** Whole number */
	SCRIPT_PARAM_INTEGER,
	/** Number, also with a fraction */
	SCRIPT_PARAM_NUMBER,
	/** Text */
	SCRIPT_PARAM_TEXT,
	/**
	 * A text as a user typed it, for example in a shell. The declaration in the script says
	 * how to read it: as a whole number, a number, true or false, or a text.
	 */
	SCRIPT_PARAM_UNTYPED,
};

/**
 * @brief The value of one parameter of a run
 *
 * The members are in the same order as in the values of the RPC service.
 */
struct script_param {
	/** Name, 1 to @ref SCRIPT_PARAM_NAME_MAX bytes and a zero byte */
	const char *name;
	/** The type selects the member of the union. */
	enum script_param_type type;
	union {
		/** Value of true or false */
		bool boolean;
		/** Value of a whole number */
		int64_t integer;
		/** Value of a number */
		double number;
		/** Value of a text, with a zero byte at its end */
		const char *text;
	};
};

/** @brief Make the value of a whole number */
static inline struct script_param script_param_integer(const char *name, int64_t value)
{
	struct script_param param = {.name = name, .type = SCRIPT_PARAM_INTEGER};

	param.integer = value;

	return param;
}

/** @brief Make the value of a number */
static inline struct script_param script_param_number(const char *name, double value)
{
	struct script_param param = {.name = name, .type = SCRIPT_PARAM_NUMBER};

	param.number = value;

	return param;
}

/** @brief Make the value of true or false */
static inline struct script_param script_param_boolean(const char *name, bool value)
{
	struct script_param param = {.name = name, .type = SCRIPT_PARAM_BOOLEAN};

	param.boolean = value;

	return param;
}

/** @brief Make the value of a text */
static inline struct script_param script_param_text(const char *name, const char *value)
{
	struct script_param param = {.name = name, .type = SCRIPT_PARAM_TEXT};

	param.text = value;

	return param;
}

/** @brief Make a value from a text that a user typed, see @ref SCRIPT_PARAM_UNTYPED */
static inline struct script_param script_param_untyped(const char *name, const char *value)
{
	struct script_param param = script_param_text(name, value);

	param.type = SCRIPT_PARAM_UNTYPED;

	return param;
}

/**
 * @brief Functions that the engine calls for each script
 *
 * The engine calls them in its own thread. They must not wait: until a function returns,
 * script_stop(), script_abort() and the time limit for teardown() cannot end the script,
 * and the next script cannot start. If a function never returns, the script never ends. A
 * function that is not needed can be NULL. All pointers are valid only during the call.
 */
struct script_listener {
	/**
	 * A script is about to run, in the thread of the engine. The call for its
	 * end comes after the run. The script does not run until the function
	 * returns.
	 */
	void (*started)(const struct script *script);
	/**
	 * The values of the parameters of this run, after the engine checked them and before
	 * setup() runs. The list has all parameters that the script declares, sorted by name,
	 * also those with their default. No value has the type @ref SCRIPT_PARAM_UNTYPED.
	 * The call does not come for a script without parameters or after a wrong value. Use
	 * less than 1 KB of stack here too.
	 */
	void (*params)(const struct script *script, const struct script_param *params,
		       size_t count);
	/**
	 * The script called print(). This call comes before the one of
	 * script_listener::output, so that a slow console does not change its time. It
	 * comes only for print(), not for the trace, for errors, or for the results that the
	 * prompt shows. Use less than 1 KB of stack here too.
	 */
	void (*print)(const struct script *script, const char *line);
	/**
	 * The script wrote one line of text. This call can come from a long chain
	 * of nested calls in the script, so it must use less than 1 KB of stack.
	 * The lines of the trace also come here, see script_trace_set().
	 */
	void (*output)(const struct script *script, const char *line);
	/**
	 * The script ended. This call comes exactly once for each successful
	 * script_start(). The function can start the next script.
	 */
	void (*ended)(const struct script_report *report);
};

/**
 * @brief Register a listener
 *
 * @param _id Name of the C variable
 * @param _output Function for the output of scripts, or NULL
 * @param _ended Function for the end of scripts, or NULL
 */
#define SCRIPT_LISTENER_DEFINE(_id, _output, _ended)                                               \
	static const STRUCT_SECTION_ITERABLE(script_listener, _id) = {                             \
		.output = _output,                                                                 \
		.ended = _ended,                                                                   \
	}

/**
 * @brief Register a listener for the start and the end of scripts
 *
 * The engine calls the listeners in the order of their names. With CONFIG_SCRIPT_RPC, the
 * listener "script_rpc" releases the claim that blocks the controlling methods of other
 * services while a script runs. The end function of a listener with a name that sorts after
 * it runs when a client can already control them.
 *
 * @param _id Name of the C variable
 * @param _started Function for the start of scripts
 * @param _ended Function for the end of scripts
 */
#define SCRIPT_LISTENER_RUN_DEFINE(_id, _started, _ended)                                          \
	static const STRUCT_SECTION_ITERABLE(script_listener, _id) = {                             \
		.started = _started,                                                               \
		.ended = _ended,                                                                   \
	}

/**
 * @brief Register a listener for the start, each print() and the end of scripts
 *
 * @param _id Name of the C variable
 * @param _started Function for the start of scripts, or NULL
 * @param _print Function for each print() of a script
 * @param _ended Function for the end of scripts, or NULL
 */
#define SCRIPT_LISTENER_PRINT_DEFINE(_id, _started, _print, _ended)                                \
	static const STRUCT_SECTION_ITERABLE(script_listener, _id) = {                             \
		.started = _started,                                                               \
		.print = _print,                                                                   \
		.ended = _ended,                                                                   \
	}

/**
 * @brief Register a listener for the values of the parameters of each run
 *
 * @param _id Name of the C variable
 * @param _params Function for the values, see script_listener::params
 */
#define SCRIPT_LISTENER_PARAMS_DEFINE(_id, _params)                                                \
	static const STRUCT_SECTION_ITERABLE(script_listener, _id) = {                             \
		.params = _params,                                                                 \
	}

/**
 * @brief Find a registered script
 *
 * @param name Name of the script
 * @return the script, or NULL if there is no script with this name
 */
const struct script *script_find(const char *name);

/**
 * @brief Start a script
 *
 * The function does not wait for the script. The script can be a registered
 * script or a variable of the caller. It must stay valid until the script ends.
 *
 * @isr_ok
 *
 * @param script The script
 * @retval 0 The script starts.
 * @retval -EINVAL The script has no name or no text.
 * @retval -EBUSY Another script runs.
 */
int script_start(const struct script *script);

/**
 * @brief Start a script with values for its parameters
 *
 * The script declares its parameters in the table @c params. A parameter without a value in
 * this list keeps its default. The engine copies the names and the texts, so the caller can
 * free them after the return.
 *
 * The engine checks the values against the declaration after the lines outside of all
 * functions ran. A wrong value ends the run with an error, see script_report::message.
 *
 * This function needs @kconfig{CONFIG_SCRIPT_PARAMS} if @p count is not 0.
 *
 * @isr_ok
 *
 * @param script The script, as for script_start()
 * @param params The values, or NULL without values
 * @param count Number of values
 * @param[out] number Number of the run since the start of the device, or NULL. It is only set
 *                    if the script starts.
 * @retval 0 The script starts.
 * @retval -EINVAL The script or a value is not valid: no name, an unknown type or a text
 *                 that is NULL.
 * @retval -ENAMETOOLONG A name is longer than @ref SCRIPT_PARAM_NAME_MAX.
 * @retval -E2BIG More than CONFIG_SCRIPT_PARAMS_MAX values.
 * @retval -ENOSPC The names and texts need more than CONFIG_SCRIPT_PARAMS_SIZE bytes.
 * @retval -ENOTSUP @kconfig{CONFIG_SCRIPT_PARAMS} is off.
 * @retval -EBUSY Another script runs.
 */
int script_start_params(const struct script *script, const struct script_param *params,
			size_t count, uint32_t *number);

/**
 * @brief Stop the running script
 *
 * The engine interrupts the script and runs its function teardown(). If
 * teardown() already runs, it continues to its end. The function does not wait
 * for the end.
 *
 * @isr_ok
 *
 * @retval 0 The script ends soon. The result in the report is not @ref SCRIPT_DONE.
 * @retval -ESRCH No script runs, or it is too late: the report can already say
 *                @ref SCRIPT_DONE.
 */
int script_stop(void);

/**
 * @brief Abort the running script
 *
 * The engine interrupts the script and does not run teardown(). If teardown()
 * already runs, the engine interrupts it too. The function does not wait for the
 * end.
 *
 * @isr_ok
 *
 * @retval 0 The script ends soon. The result in the report is @ref SCRIPT_ABORTED.
 * @retval -ESRCH No script runs, or it is too late: the report can already say
 *                @ref SCRIPT_DONE.
 */
int script_abort(void);

/**
 * @brief Stop one run
 *
 * As script_stop(), but only if this run is the one that runs. The engine compares the number
 * and stops in one step. Use this function if the request can come late, for example from
 * another computer: it never stops the next script.
 *
 * @isr_ok
 *
 * @param number Number of the run, see script_start_params()
 * @retval 0 The script ends soon.
 * @retval -ESRCH This run does not run, or it is too late, see script_stop().
 */
int script_stop_run(uint32_t number);

/**
 * @brief Abort one run
 *
 * As script_abort(), but only if this run is the one that runs, see script_stop_run().
 *
 * @isr_ok
 *
 * @param number Number of the run, see script_start_params()
 * @retval 0 The script ends soon.
 * @retval -ESRCH This run does not run, or it is too late, see script_abort().
 */
int script_abort_run(uint32_t number);

/**
 * @brief Function that writes to the console of the prompt
 *
 * The engine calls it in its own thread. The function can wait for the console.
 *
 * @param text Text, not always a complete line
 */
typedef void (*script_repl_write_t)(const char *text);

/**
 * @brief Start the prompt
 *
 * The prompt counts as the one script that runs, until the user leaves it with Ctrl+D.
 * Then the report comes with the result @ref SCRIPT_DONE, and teardown() does not run.
 * script_stop() and script_abort() also end the prompt, and script_stop() runs a
 * function teardown().
 *
 * The output and the errors of each input go to script_listener::output. This function
 * needs @kconfig{CONFIG_SCRIPT_REPL}.
 *
 * @isr_ok
 *
 * @param script The engine loads the functions of this script and does not call them. Lines
 *               outside of functions run.
 *               The script needs a function main(). NULL starts an empty prompt with
 *               the name "repl".
 * @param write Function that writes to the console
 * @retval 0 The prompt starts.
 * @retval -EINVAL The script has no name or no text, or write is NULL.
 * @retval -EBUSY Another script runs.
 */
int script_repl_start(const struct script *script, script_repl_write_t write);

/**
 * @brief Give bytes from the console to the prompt
 *
 * Ctrl+C ends the current input at once. Without a prompt, the function has no effect.
 *
 * @isr_ok
 *
 * @param data The bytes
 * @param size Number of bytes
 */
void script_repl_input(const uint8_t *data, size_t size);

/**
 * @brief Tell the engine that the state of a service changed
 *
 * If the running script waits for a condition, the engine checks it again soon. The
 * new state must be visible before this call. Without a running script, the
 * function has no effect.
 *
 * @isr_ok
 */
void script_state_changed(void);

/**
 * @brief Get the running script
 *
 * @isr_ok
 *
 * @return the script, or NULL if no script runs
 */
const struct script *script_running(void);

/**
 * @brief Get the memory use of the running script or of the last script
 *
 * @param heap Memory use
 */
void script_heap_get(struct script_heap *heap);

/**
 * @brief Get the status of the running script
 *
 * The line of a function that waits is correct. While a function calculates, the
 * engine reads its line only after each @kconfig{CONFIG_SCRIPT_STATUS_INTERVAL}
 * instructions. This function needs @kconfig{CONFIG_SCRIPT_STATUS}.
 *
 * @isr_ok
 *
 * @param[out] status The status
 * @param[out] strands The functions that run side by side
 * @param size Number of entries in @p strands. If more functions run, the others are
 *             missing, but script_status::strand_count includes them.
 * @retval 0 Success
 * @retval -ESRCH No script runs.
 */
int script_status_get(struct script_status *status, struct script_strand *strands, size_t size);

/**
 * @brief Switch the trace on or off
 *
 * While the trace is on, the engine writes a text such as "trace: line 7" for each
 * line, before it runs. The text goes to script_listener::output, and the script
 * waits until the function returns. The setting stays for the next scripts. If
 * teardown() reaches its time limit, the engine switches the trace off for this script,
 * and teardown() gets the same time again. This function needs @kconfig{CONFIG_SCRIPT_TRACE}.
 *
 * @isr_ok
 *
 * @param on True to switch the trace on
 */
void script_trace_set(bool on);

/**
 * @brief Get the name of a phase
 *
 * @param phase The phase
 * @return the name, for example "main"
 */
const char *script_phase_name(enum script_phase phase);

/**
 * @brief Get the name of a result
 *
 * @param result The result
 * @return the name, for example "done"
 */
const char *script_result_name(enum script_result result);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_SCRIPT_SCRIPT_H_ */
