/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Connects the script engine to the RPC service. The engine does not know this file.
 *
 * The methods run in the thread of the RPC, the listener of the engine in the thread of the
 * engine. Two claims of the group "script" block the other groups: one from the method "start"
 * until the engine runs the script, and one as long as a script runs, also one from the shell.
 *
 * When the session of a client ends, the script that this client started gets a stop, and after
 * a time an abort, if teardown() did not begin.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/crc.h>

#include <bridle/boot_number.h>
#include <bridle/rpc/rpc.h>
#include <bridle/script/fs.h>
#include <bridle/script/script.h>

#include "script_backend.h"

#ifdef CONFIG_SCRIPT_LOG
#include <bridle/script/log.h>
#include "script_log.h"
#endif

#ifdef CONFIG_SCRIPT_FS
#include <zephyr/fs/fs.h>
#endif

/* The results of this number of runs stay in RAM. */
#define RESULT_COUNT 4
#define NAME_SIZE    (SCRIPT_FS_NAME_MAX + 1)

RPC_GROUP_DEFINE(script, "Scripts that run on the device");

/* See the comment at the top, and struct rpc_claim */
RPC_CLAIM_DEFINE(claim_start, script);
RPC_CLAIM_DEFINE(claim_run, script);

/* ---- The results of the last runs ---- */

struct run_result {
	uint32_t run;
	uint32_t duration_ms;
	/* A text of script_result_name(), or NULL while the script runs */
	const char *result;
	/* CRC-32 of the text, as in the record of runs */
	uint32_t version;
	char name[NAME_SIZE];
	char message[CONFIG_SCRIPT_MESSAGE_SIZE];
};

static struct k_spinlock results_lock;
static struct run_result results[RESULT_COUNT];

/* The names and texts of a result point to these buffers. Only the thread of the RPC uses them. */
static struct run_result answer;
static char name_answer[NAME_SIZE];

#ifdef CONFIG_SCRIPT_LOG
/*
 * The record of runs has numbers of its own, which continue after a reset. This table keeps the
 * number of the record of each run, for a result that is not in RAM any more.
 */
static struct {
	uint32_t run;
	uint32_t record;
} records[CONFIG_SCRIPT_LOG_RECORDS];

/* The listener of the record runs before this one, because of its name. */
static void keep_record(uint32_t number)
{
	uint32_t record = script_log_current();

	K_SPINLOCK(&results_lock) {
		records[number % ARRAY_SIZE(records)].run = number;
		records[number % ARRAY_SIZE(records)].record = record;
	}
}

/* Fill the answer from the record of a run. Only the thread of the RPC calls this. */
static bool read_record(uint32_t number)
{
	static struct script_log_record record;
	uint32_t found = 0;

	K_SPINLOCK(&results_lock) {
		if (records[number % ARRAY_SIZE(records)].run == number) {
			found = records[number % ARRAY_SIZE(records)].record;
		}
	}
	if (found == 0 || script_log_read(found, &record) != 0 ||
	    record.state == SCRIPT_LOG_RUNNING || record.state == SCRIPT_LOG_NO_END) {
		return false;
	}

	/* The record has its own number for this result. */
	answer.result = script_result_name(record.state == SCRIPT_LOG_REFUSED
						   ? SCRIPT_REFUSED
						   : (enum script_result)record.state);
	answer.duration_ms = record.duration_ms;
	answer.version = record.version;
	strncpy(answer.name, record.name, sizeof(answer.name) - 1);
	strncpy(answer.message, record.error, sizeof(answer.message) - 1);

	return true;
}
#else
static void keep_record(uint32_t number)
{
	ARG_UNUSED(number);
}

static bool read_record(uint32_t number)
{
	ARG_UNUSED(number);

	return false;
}
#endif

static void started(const struct script *script)
{
	uint32_t number = script_run_number();
	struct run_result *result = &results[number % RESULT_COUNT];
	uint32_t version = crc32_ieee((const uint8_t *)script->text, script->size);

	K_SPINLOCK(&results_lock) {
		*result = (struct run_result){.run = number, .version = version};
		strncpy(result->name, script->name, sizeof(result->name) - 1);
	}

	keep_record(number);
	rpc_claim_take(&claim_run, "script %s, run %u", script->name, number);
	rpc_claim_release(&claim_start);
}

static void ended(const struct script_report *report)
{
	struct run_result *result = &results[script_run_number() % RESULT_COUNT];

	K_SPINLOCK(&results_lock) {
		result->duration_ms = report->duration_ms;
		result->result = script_result_name(report->result);
		strncpy(result->message, report->message, sizeof(result->message) - 1);
	}

	/* After the result, so that a client that gets the event finds it. */
	rpc_claim_release(&claim_run);
}

/* The linker sorts the listeners by name. This one runs before the telemetry. */
SCRIPT_LISTENER_RUN_DEFINE(script_rpc, started, ended);

/* ---- Methods for the runs ---- */

/* The error for a call that is not possible while a script runs */
static int busy(struct rpc_call *call)
{
	char name[NAME_SIZE] = "";
	uint32_t number;

	if (!script_run_get(name, sizeof(name), &number)) {
		/* It ended just now. */
		K_SPINLOCK(&results_lock) {
			const struct run_result *result = &results[number % RESULT_COUNT];

			if (result->run == number) {
				strcpy(name, result->name);
			}
		}
	}
	if (name[0] == '\0') {
		strcpy(name, "?");
	}

	return rpc_fail(call, RPC_ERROR_BUSY, NULL, "script %s, run %u", name, number);
}

/* The number of the last run that the RPC started and that still belongs to a session */
static uint32_t own_run;

struct start_params {
	const char *name;
	struct rpc_values values;
};

struct start_result {
	uint32_t run;
	int64_t boot;
};

/*
 * The script of a file, or without a file the script of the firmware. A file that cannot be
 * loaded is an error: the caller does not see a message, unlike a user of the shell.
 */
static int start_by_name(const char *name, const struct script_param *list, size_t count,
			 uint32_t *number)
{
	const struct script *script = script_find(name);
	int rc = -ENOENT;

#ifdef CONFIG_SCRIPT_FS
	rc = script_fs_start_params(name, list, count, number);
#endif
	if (rc == -ENOENT && script != NULL) {
		rc = script_start_params(script, list, count, number);
	}

	return rc;
}

static int start_error(struct rpc_call *call, const char *name, int rc)
{
	switch (rc) {
	case -EBUSY:
		return busy(call);
	case -ENOENT:
		return rpc_fail(call, RPC_ERROR_NOT_FOUND, "name", "there is no script %s", name);
	case -EINVAL:
	case -ENAMETOOLONG:
		return rpc_fail(call, RPC_ERROR_BAD_PARAM, "values",
				"a name of a value is empty or longer than %d bytes",
				SCRIPT_PARAM_NAME_MAX);
	case -E2BIG:
	case -ENOSPC:
		return rpc_fail(call, RPC_ERROR_OUT_OF_RANGE, "values",
				"too many values, or their names and texts are too long");
	case -ENOTSUP:
		return rpc_fail(call, RPC_ERROR_BAD_PARAM, "values",
				"this device has no parameters for scripts");
	case -EFBIG:
		return rpc_fail(call, RPC_ERROR_FAILED, "name",
				"the file of %s is larger than the engine can load", name);
	case -ENODATA:
		return rpc_fail(call, RPC_ERROR_FAILED, "name", "the file of %s is empty", name);
	default:
		return rpc_fail(call, RPC_ERROR_FAILED, NULL, "cannot start %s (error %d)", name,
				rc);
	}
}

/* A value of a message has the same layout as a value for the engine. */
#define SAME_PLACE(_rpc, _script)                                                                  \
	BUILD_ASSERT(offsetof(struct rpc_value, _rpc) == offsetof(struct script_param, _script))
BUILD_ASSERT(sizeof(struct rpc_value) == sizeof(struct script_param));
SAME_PLACE(name, name);
SAME_PLACE(type, type);
SAME_PLACE(boolean, boolean);
SAME_PLACE(integer, integer);
SAME_PLACE(real, number);
SAME_PLACE(text, text);
BUILD_ASSERT((int)RPC_VALUE_BOOL == (int)SCRIPT_PARAM_BOOLEAN &&
	     (int)RPC_VALUE_INTEGER == (int)SCRIPT_PARAM_INTEGER &&
	     (int)RPC_VALUE_REAL == (int)SCRIPT_PARAM_NUMBER &&
	     (int)RPC_VALUE_TEXT == (int)SCRIPT_PARAM_TEXT);

static int start(struct rpc_call *call, const struct start_params *params,
		 struct start_result *result)
{
	/* The engine copies the values, see BUILD_ASSERT above. */
	const struct script_param *values = (const struct script_param *)params->values.items;
	size_t count = params->values.count;
	uint32_t number;
	int rc;

	/* Without a claim, because the claim of a script that runs is enough. */
	if (script_running() != NULL) {
		return busy(call);
	}

	/* No controlling method of another group runs between the answer and the script. */
	rpc_claim_take(&claim_start, "script %s starts", params->name);
	rc = start_by_name(params->name, values, count, &number);
	if (rc != 0) {
		rpc_claim_release(&claim_start);
		return start_error(call, params->name, rc);
	}

	/* The reason has the number of the run now, also before the engine runs the script. */
	rpc_claim_take(&claim_start, "script %s, run %u", params->name, number);
	own_run = number;
	result->run = number;
	result->boot = boot_number_get();

	return 0;
}

struct run_params {
	uint32_t run;
};

/*
 * The number of the run is necessary: a stop that comes late must not end the next script.
 * The engine compares the number and stops in one step.
 */
static int end_run(struct rpc_call *call, uint32_t run, int (*end)(uint32_t number))
{
	if (end(run) != 0) {
		return rpc_fail(call, RPC_ERROR_NOT_FOUND, "run", "run %u does not run", run);
	}

	return 0;
}

static int stop(struct rpc_call *call, const struct run_params *params, struct rpc_none *result)
{
	ARG_UNUSED(result);

	return end_run(call, params->run, script_stop_run);
}

static int abort_run(struct rpc_call *call, const struct run_params *params,
		     struct rpc_none *result)
{
	ARG_UNUSED(result);

	return end_run(call, params->run, script_abort_run);
}

struct status_result {
	bool running;
	uint32_t run;
	int64_t boot;
	const char *name;
};

static int status(struct rpc_call *call, const struct rpc_none *params,
		  struct status_result *result)
{
	ARG_UNUSED(call);
	ARG_UNUSED(params);

	result->running = script_run_get(name_answer, sizeof(name_answer), &result->run);
	/* A run that ended counts until its result is there. */
	if (!result->running) {
		K_SPINLOCK(&results_lock) {
			const struct run_result *last = &results[result->run % RESULT_COUNT];

			if (last->run == result->run && last->run != 0 && last->result == NULL) {
				strcpy(name_answer, last->name);
				result->running = true;
			}
		}
	}
	result->boot = boot_number_get();
	result->name = result->running ? name_answer : NULL;

	return 0;
}

struct result_result {
	const char *name;
	const char *result;
	const char *error;
	uint32_t duration;
	uint32_t version;
	int64_t boot;
};

/*
 * The last runs are in RAM, older ones in the record of runs, if there is one. A client can tell
 * a run that still goes on, a run that never was, and a result that is not kept any more.
 */
static int result_of(struct rpc_call *call, const struct run_params *params,
		     struct result_result *result)
{
	uint32_t last;

	K_SPINLOCK(&results_lock) {
		answer = results[params->run % RESULT_COUNT];
	}

	if (answer.run != params->run) {
		bool runs;

		answer = (struct run_result){0};
		runs = script_run_get(answer.name, sizeof(answer.name), &last);
		if (params->run > last) {
			return rpc_fail(call, RPC_ERROR_NOT_FOUND, "run", "there is no run %u",
					params->run);
		}
		/* The engine did not call the listener for a run that just started. */
		if (!(runs && params->run == last) && !read_record(params->run)) {
			return rpc_fail(call, RPC_ERROR_BAD_STATE, "run",
					"the result of run %u is not kept any more", params->run);
		}
	}

	result->name = answer.name;
	result->result = answer.result;
	result->error = answer.message[0] != '\0' ? answer.message : NULL;
	result->duration = answer.duration_ms;
	result->version = answer.version;
	result->boot = boot_number_get();

	return 0;
}

#ifdef CONFIG_SCRIPT_FS
/* Remove the file that a reset during an upload left. */
static void remove_old_upload(void);
#endif

/* ---- The list of the scripts ---- */

struct list_params {
	uint32_t index;
};

struct list_result {
	const char *name;
	bool file;
	uint32_t size;
	uint32_t version;
};

/* The scripts that a start finds: the files, then the firmware without a file of its name. */
struct list_search {
	uint32_t index;
	uint32_t count;
	bool found;
};

#ifdef CONFIG_SCRIPT_FS
static void list_file(const char *name, void *user_data)
{
	struct list_search *search = user_data;

	if (search->count++ == search->index) {
		strncpy(name_answer, name, sizeof(name_answer) - 1);
		search->found = true;
	}
}
#endif

static int list(struct rpc_call *call, const struct list_params *params, struct list_result *result)
{
	struct list_search search = {.index = params->index};

#ifdef CONFIG_SCRIPT_FS
	int rc;

	remove_old_upload();
	rc = script_fs_foreach(list_file, &search);

	if (rc != 0) {
		return rpc_fail(call, RPC_ERROR_FAILED, NULL,
				"cannot read the folder of the scripts (error %d)", rc);
	}
	if (search.found) {
		result->name = name_answer;
		result->file = true;
		/*
		 * A file that cannot be read has the version 0. Its size is 0 too if it is empty
		 * or too large.
		 */
		(void)script_fs_version(name_answer, &result->size, &result->version);
		return 0;
	}
#endif
	STRUCT_SECTION_FOREACH(script, script) {
#ifdef CONFIG_SCRIPT_FS
		if (script_fs_exists(script->name)) {
			continue;
		}
#endif
		if (search.count++ == search.index) {
			result->name = script->name;
			result->size = script->size;
			result->version = crc32_ieee((const uint8_t *)script->text, script->size);
			return 0;
		}
	}

	return rpc_fail(call, RPC_ERROR_NOT_FOUND, "index", "there are %u scripts", search.count);
}

/* ---- Upload and delete ---- */

#ifdef CONFIG_SCRIPT_FS

/* As for MCUmgr: the name starts with a dot, so it is not the name of a script. */
#define UPLOAD_PATH CONFIG_SCRIPT_FS_PATH "/.upload-rpc"

/*
 * The one upload of the session. Only the thread of the RPC uses it. The data goes into a file
 * that is not a script, and the complete file becomes a script in one step. No file stays open
 * between two calls.
 */
static struct {
	char name[NAME_SIZE];
	uint32_t size;
	uint32_t crc;
	/* Number of bytes in the file, and their checksum */
	uint32_t offset;
	uint32_t data_crc;
	bool active;
} upload;

static void upload_discard(void)
{
	static struct fs_dirent entry;

	upload.active = false;
	/* fs_unlink() writes an error message if there is no file. */
	if (fs_stat(UPLOAD_PATH, &entry) == 0) {
		(void)fs_unlink(UPLOAD_PATH);
	}
}

static void remove_old_upload(void)
{
	if (!upload.active) {
		upload_discard();
	}
}

/*
 * A reset during an upload leaves a file that takes space, also from other ways to send a script.
 * Remove it before the first of them can begin. A file system that the application mounts later
 * gets this at the first call of the RPC.
 */
static int remove_at_start(void)
{
	remove_old_upload();

	return 0;
}

SYS_INIT(remove_at_start, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

struct upload_begin_params {
	const char *name;
	uint32_t size;
	uint32_t crc;
};

static int create_upload_file(void)
{
	static struct fs_dirent entry;
	struct fs_file_t file;
	int rc = 0;

	if (fs_stat(CONFIG_SCRIPT_FS_PATH, &entry) == -ENOENT) {
		rc = fs_mkdir(CONFIG_SCRIPT_FS_PATH);
	}
	if (rc != 0) {
		return rc;
	}
	/* An old file can be there. It must be empty now. */
	fs_file_t_init(&file);
	rc = fs_open(&file, UPLOAD_PATH, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);

	return rc == 0 ? fs_close(&file) : rc;
}

static int upload_begin(struct rpc_call *call, const struct upload_begin_params *params,
			struct rpc_none *result)
{
	int rc;

	ARG_UNUSED(result);

	if (script_running() != NULL) {
		return busy(call);
	}
	/* First the name: a wrong call does not end the upload. */
	if (!script_fs_name_is_valid(params->name)) {
		return rpc_fail(call, RPC_ERROR_BAD_PARAM, "name",
				"a name has letters, digits, \"_\", \"-\" and \".\", "
				"and does not start with \".\"");
	}
	upload_discard();
	rc = create_upload_file();
	if (rc != 0) {
		return rpc_fail(call, RPC_ERROR_FAILED, NULL, "cannot write a file (error %d)", rc);
	}

	strcpy(upload.name, params->name);
	upload.size = params->size;
	upload.crc = params->crc;
	upload.offset = 0;
	upload.data_crc = 0;
	upload.active = true;

	return 0;
}

struct upload_write_params {
	uint32_t offset;
	struct rpc_bytes data;
};

static int append(const struct rpc_bytes *data)
{
	struct fs_file_t file;
	ssize_t count = 0;
	int close_rc;
	int rc;

	fs_file_t_init(&file);
	rc = fs_open(&file, UPLOAD_PATH, FS_O_WRITE);
	if (rc != 0) {
		return rc;
	}
	rc = fs_seek(&file, 0, FS_SEEK_END);
	/* For example after a format of the file system */
	if (rc == 0 && fs_tell(&file) != (off_t)upload.offset) {
		rc = -EIO;
	}
	if (rc == 0) {
		count = fs_write(&file, data->data, data->size);
		if (count != (ssize_t)data->size) {
			rc = (count < 0) ? (int)count : -ENOSPC;
		}
	}
	/* The data can still be in a buffer. Without this check, a script can be short. */
	close_rc = fs_close(&file);

	return (rc != 0) ? rc : close_rc;
}

static int upload_write(struct rpc_call *call, const struct upload_write_params *params,
			struct rpc_none *result)
{
	int rc;

	ARG_UNUSED(result);

	if (script_running() != NULL) {
		return busy(call);
	}
	if (!upload.active) {
		return rpc_fail(call, RPC_ERROR_BAD_STATE, NULL, "there is no upload");
	}
	if (params->offset != upload.offset) {
		return rpc_fail(call, RPC_ERROR_BAD_STATE, "offset", "the offset must be %u",
				upload.offset);
	}
	if (params->data.size > upload.size - upload.offset) {
		upload_discard();
		return rpc_fail(call, RPC_ERROR_OUT_OF_RANGE, "data",
				"more data than the size of the upload");
	}
	rc = append(&params->data);
	if (rc != 0) {
		upload_discard();
		return rpc_fail(call, RPC_ERROR_FAILED, NULL, "cannot write a file (error %d)", rc);
	}
	upload.offset += params->data.size;
	upload.data_crc = crc32_ieee_update(upload.data_crc, params->data.data, params->data.size);

	return 0;
}

static int upload_finish(struct rpc_call *call, const struct rpc_none *params,
			 struct rpc_none *result)
{
	static struct fs_dirent entry;
	int rc;

	ARG_UNUSED(params);
	ARG_UNUSED(result);

	if (script_running() != NULL) {
		return busy(call);
	}
	if (!upload.active) {
		return rpc_fail(call, RPC_ERROR_BAD_STATE, NULL, "there is no upload");
	}
	if (upload.offset != upload.size) {
		return rpc_fail(call, RPC_ERROR_BAD_STATE, NULL, "%u of %u bytes arrived",
				upload.offset, upload.size);
	}
	if (upload.data_crc != upload.crc) {
		upload_discard();
		return rpc_fail(call, RPC_ERROR_FAILED, "crc", "the CRC-32 of the data is %u",
				upload.data_crc);
	}
	rc = fs_stat(UPLOAD_PATH, &entry);
	if (rc == 0 && entry.size != upload.size) {
		rc = -EIO;
	}
	if (rc == 0) {
		rc = script_fs_install(UPLOAD_PATH, upload.name);
	}
	if (rc != 0) {
		upload_discard();
		return rpc_fail(call, RPC_ERROR_FAILED, NULL, "cannot keep the file (error %d)",
				rc);
	}
	upload.active = false;

	return 0;
}

struct delete_params {
	const char *name;
};

static int delete_script(struct rpc_call *call, const struct delete_params *params,
			 struct rpc_none *result)
{
	int rc;

	ARG_UNUSED(result);

	if (script_running() != NULL) {
		return busy(call);
	}
	remove_old_upload();
	rc = script_fs_remove(params->name);
	if (rc == -ENOENT) {
		return rpc_fail(call, RPC_ERROR_NOT_FOUND, "name",
				"there is no file of a script %s", params->name);
	}
	if (rc != 0) {
		return rpc_fail(call, RPC_ERROR_FAILED, NULL, "cannot remove the file (error %d)",
				rc);
	}

	return 0;
}

#endif /* CONFIG_SCRIPT_FS */

/* ---- The end of a session ---- */

/* The run that gets an abort if its teardown() does not begin in time */
static atomic_t doomed_run;

static void abort_doomed(struct k_work *work)
{
	ARG_UNUSED(work);

	/* No effect if the run ended. */
	(void)script_abort_before_teardown((uint32_t)atomic_get(&doomed_run));
}

static K_WORK_DELAYABLE_DEFINE(abort_work, abort_doomed);

/*
 * The client is lost or said goodbye. This function must not wait: it asks for the stop, and
 * the work queue asks for the abort later.
 */
static void session_ended(enum rpc_end end)
{
	uint32_t number = own_run;

	ARG_UNUSED(end);

	own_run = 0;
#ifdef CONFIG_SCRIPT_FS
	if (upload.active) {
		upload_discard();
	}
#endif
	/* No effect if the run of this client ended, also if another script runs now. */
	if (number != 0 && script_stop_run(number) == 0) {
		/* The work of an older run must not abort this one at once. */
		(void)k_work_cancel_delayable(&abort_work);
		atomic_set(&doomed_run, (atomic_val_t)number);
		(void)k_work_schedule(&abort_work, K_MSEC(CONFIG_SCRIPT_RPC_ABORT_TIMEOUT_MS));
	}
}

RPC_LISTENER_DEFINE(script_rpc_session, session_ended);

/* ---- Description of the methods ---- */

#define RUN_PARAM                                                                                  \
	RPC_PARAMS(struct run_params, RPC_PARAM(run, "", RPC_LIMITS(1, 4294967295.0),              \
						RPC_REQUIRED, "Number of the run"))

#define BOOT_FIELD RPC_FIELD(boot, "", "Number of the start of the device")

RPC_METHOD_DEFINE(script, list, RPC_READS, "Read one script of the list", list,
		  RPC_PARAMS(struct list_params, RPC_PARAM(index, "", RPC_NO_LIMITS, RPC_REQUIRED,
							   "From 0, until the error not_found")),
		  RPC_RESULT(struct list_result, RPC_FIELD(name, "", "Name of the script"),
			     RPC_FIELD(file, "",
				       "The script is in a file, not a part of the firmware"),
			     RPC_FIELD(size, "bytes", "Size of the text"),
			     RPC_FIELD(version, "", "CRC-32 of the text, as in the run log")));

RPC_METHOD_DEFINE(script, start, RPC_CONTROLS, "Start a script", start,
		  RPC_PARAMS(struct start_params,
			     RPC_PARAM(name, "", RPC_NO_LIMITS, RPC_REQUIRED, "Name of the script"),
			     RPC_PARAM(values, "", RPC_NO_LIMITS, RPC_DEFAULT_EMPTY,
				       "Values for the parameters of the script")),
		  RPC_RESULT(struct start_result, RPC_FIELD(run, "", "Number of the run"),
			     BOOT_FIELD));

RPC_METHOD_DEFINE(script, stop, RPC_ALWAYS, "Stop a run, its teardown() runs", stop, RUN_PARAM,
		  RPC_NO_RESULT);

RPC_METHOD_DEFINE(script, abort, RPC_ALWAYS, "End a run at once, without teardown()", abort_run,
		  RUN_PARAM, RPC_NO_RESULT);

RPC_METHOD_DEFINE(script, status, RPC_READS, "Read which script runs", status, RPC_NO_PARAMS,
		  RPC_RESULT(struct status_result,
			     RPC_FIELD(running, "", "A script or a prompt runs"),
			     RPC_FIELD(run, "", "Number of this run or of the last one, 0 without"),
			     BOOT_FIELD, RPC_FIELD(name, "", "Name of the script that runs")));

RPC_METHOD_DEFINE(
	script, result, RPC_READS, "Read the result of a run", result_of, RUN_PARAM,
	RPC_RESULT(struct result_result, RPC_FIELD(name, "", "Name of the script"),
		   RPC_FIELD(result, "",
			     "done, failed, stopped, aborted or refused, no value while it runs"),
		   RPC_FIELD(error, "", "Message of the first error"),
		   RPC_FIELD(duration, "ms", "Duration of the run"),
		   RPC_FIELD(version, "", "CRC-32 of the text that ran, only with a result"),
		   BOOT_FIELD));

#ifdef CONFIG_SCRIPT_FS
RPC_METHOD_DEFINE(script, begin, RPC_CONTROLS, "Begin to send a script", upload_begin,
		  RPC_PARAMS(struct upload_begin_params,
			     RPC_PARAM(name, "", RPC_LIMITS(1, SCRIPT_FS_NAME_MAX), RPC_REQUIRED,
				       "Name of the script"),
			     RPC_PARAM(size, "bytes", RPC_LIMITS(1, CONFIG_SCRIPT_FS_MAX_SIZE),
				       RPC_REQUIRED, "Size of the file"),
			     RPC_PARAM(crc, "", RPC_NO_LIMITS, RPC_REQUIRED,
				       "CRC-32 (IEEE 802.3) of the file")),
		  RPC_NO_RESULT);

RPC_METHOD_DEFINE(script, write, RPC_CONTROLS, "Send the next part of the script", upload_write,
		  RPC_PARAMS(struct upload_write_params,
			     RPC_PARAM(offset, "bytes", RPC_NO_LIMITS, RPC_REQUIRED,
				       "Number of bytes that were sent before"),
			     RPC_PARAM(data, "", RPC_NO_LIMITS, RPC_REQUIRED, "The bytes")),
		  RPC_NO_RESULT);

RPC_METHOD_DEFINE(script, finish, RPC_CONTROLS, "Check the file and keep it as the script",
		  upload_finish, RPC_NO_PARAMS, RPC_NO_RESULT);

RPC_METHOD_DEFINE(script, delete, RPC_CONTROLS, "Remove the file of a script", delete_script,
		  RPC_PARAMS(struct delete_params, RPC_PARAM(name, "", RPC_NO_LIMITS, RPC_REQUIRED,
							     "Name of the script")),
		  RPC_NO_RESULT);
#endif
