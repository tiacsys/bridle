/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Receive scripts with MCUmgr.
 *
 * This file answers the command "file upload" of the MCUmgr file system group.
 * It replaces the file system group of Zephyr, for two reasons:
 *
 * - The group of Zephyr writes into the file that the client names. A broken
 *   transfer leaves a part of a script there.
 * - If a second upload of the same file starts before the group of Zephyr
 *   closed the file of a broken upload, the group appends the new data to the
 *   old part. The result has the right length and the wrong content.
 *
 * Here, the data goes into a file that is not a script. The complete file
 * becomes a script in one step. No other command of the group exists, so a
 * client cannot read or write other files.
 *
 * A packet does not tell which client sent it. While an upload is active, no
 * other upload can start, and the upload accepts data only from its transport.
 * An upload is active until no packet arrived for some time.
 *
 * No file stays open between two packets. The file system can be unmounted at
 * any time.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/kernel.h>
#include <zephyr/mgmt/mcumgr/grp/fs_mgmt/fs_mgmt.h>
#include <zephyr/mgmt/mcumgr/mgmt/handlers.h>
#include <zephyr/mgmt/mcumgr/mgmt/mgmt.h>
#include <zephyr/mgmt/mcumgr/smp/smp.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/util.h>

#include <zcbor_common.h>
#include <zcbor_decode.h>
#include <zcbor_encode.h>

#include <mgmt/mcumgr/util/zcbor_bulk.h>

#ifdef CONFIG_SCRIPT_MCUMGR_NO_RESET
#include <zephyr/mgmt/mcumgr/mgmt/callbacks.h>
#endif

#include <bridle/script/fs.h>

/* The name starts with a dot, so it is not the name of a script. */
#define UPLOAD_PATH CONFIG_SCRIPT_FS_PATH "/.upload"

/*
 * The state of the upload. Only the thread of MCUmgr that runs the commands uses
 * it.
 */
static struct {
	/* Name of the script of the upload */
	char name[SCRIPT_FS_NAME_MAX + 1];
	/* Transport of the first packet */
	const struct smp_transport *transport;
	/* Size of the file, from the first packet */
	size_t size;
	/* Number of bytes that are in the file */
	size_t offset;
	/* The last data, to know a packet that comes again */
	size_t last_length;
	uint32_t last_crc;
	/* Time of the last data */
	int64_t time;
	/* True while the upload waits for data */
	bool busy;
	/* True if the upload of this name is complete */
	bool complete;
} upload;

/* Get the name of the script from the path that the client sends. */
static bool script_of_path(const struct zcbor_string *path, char *name)
{
	const size_t prefix = strlen(CONFIG_SCRIPT_FS_PATH "/");
	const size_t extension = strlen(CONFIG_SCRIPT_FS_EXTENSION);
	const char *text = (const char *)path->value;
	size_t length;

	if (path->len <= prefix + extension ||
	    path->len - prefix - extension > SCRIPT_FS_NAME_MAX ||
	    memcmp(text, CONFIG_SCRIPT_FS_PATH "/", prefix) != 0 ||
	    memcmp(&text[path->len - extension], CONFIG_SCRIPT_FS_EXTENSION, extension) != 0) {
		return false;
	}

	length = path->len - prefix - extension;
	memcpy(name, &text[prefix], length);
	name[length] = '\0';

	/* A zero byte makes the name shorter than the path. */
	return strlen(name) == length && script_fs_name_is_valid(name);
}

/* True if an upload still gets data */
static bool active(void)
{
	return upload.busy && k_uptime_get() - upload.time < CONFIG_SCRIPT_MCUMGR_IDLE_TIMEOUT_MS;
}

/* Remove the file of an upload that is not complete. */
static void discard(void)
{
	static struct fs_dirent entry;

	upload.busy = false;
	upload.complete = false;

	if (fs_stat(UPLOAD_PATH, &entry) == 0) {
		(void)fs_unlink(UPLOAD_PATH);
	}
}

static int begin(const char *name, const struct smp_transport *transport, size_t size)
{
	static struct fs_dirent entry;
	struct fs_file_t file;
	int rc = 0;

	upload.busy = false;
	upload.complete = false;

	if (fs_stat(CONFIG_SCRIPT_FS_PATH, &entry) == -ENOENT) {
		rc = fs_mkdir(CONFIG_SCRIPT_FS_PATH);
	}
	if (rc != 0) {
		return rc;
	}

	/* An old file can be there. It must be empty now. */
	fs_file_t_init(&file);
	rc = fs_open(&file, UPLOAD_PATH, FS_O_CREATE | FS_O_WRITE | FS_O_TRUNC);
	if (rc != 0) {
		return rc;
	}
	rc = fs_close(&file);
	if (rc != 0) {
		return rc;
	}

	strcpy(upload.name, name);
	upload.transport = transport;
	upload.size = size;
	upload.offset = 0;
	upload.last_length = 0;
	upload.busy = true;

	return 0;
}

/* Write the data at the end of the file. */
static int write_data(const struct zcbor_string *data)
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
	if (rc == 0 && fs_tell(&file) != (off_t)upload.offset) {
		rc = -EIO;
	}
	if (rc == 0 && data->len > 0) {
		count = fs_write(&file, data->value, data->len);
		if (count != (ssize_t)data->len) {
			rc = (count < 0) ? (int)count : -ENOSPC;
		}
	}
	/* The data can still be in a buffer. Without this check, a script can be short. */
	close_rc = fs_close(&file);

	return (rc != 0) ? rc : close_rc;
}

/* Add data to the file. With the last data, the file becomes the script. */
static int append(const struct zcbor_string *data)
{
	static struct fs_dirent entry;
	int rc = write_data(data);

	if (rc != 0) {
		return rc;
	}
	upload.offset += data->len;
	upload.last_length = data->len;
	upload.last_crc = crc32_ieee(data->value, data->len);
	upload.time = k_uptime_get();
	if (upload.offset < upload.size) {
		return 0;
	}

	rc = fs_stat(UPLOAD_PATH, &entry);
	if (rc == 0 && entry.size != upload.size) {
		rc = -EIO;
	}
	if (rc == 0) {
		rc = script_fs_install(UPLOAD_PATH, upload.name);
	}
	upload.busy = false;
	upload.complete = (rc == 0);

	return rc;
}

/* True if the client sends the last data again, because it got no answer. */
static bool is_last_data(uint64_t offset, const struct zcbor_string *data)
{
	return data->len == upload.last_length && offset + data->len == upload.offset &&
	       crc32_ieee(data->value, data->len) == upload.last_crc;
}

static int fail(zcbor_state_t *zse, int error)
{
	return smp_add_cmd_err(zse, MGMT_GROUP_ID_FS, error) ? MGMT_ERR_EOK : MGMT_ERR_EMSGSIZE;
}

/* The answer tells the client where to continue. */
static int proceed(zcbor_state_t *zse, size_t offset)
{
	bool ok = true;

	if (IS_ENABLED(CONFIG_MCUMGR_SMP_LEGACY_RC_BEHAVIOUR)) {
		ok = zcbor_tstr_put_lit(zse, "rc") && zcbor_int32_put(zse, MGMT_ERR_EOK);
	}
	ok = ok && zcbor_tstr_put_lit(zse, "off") && zcbor_uint64_put(zse, offset);

	return ok ? MGMT_ERR_EOK : MGMT_ERR_EMSGSIZE;
}

static int cmd_upload(struct smp_streamer *ctxt)
{
	zcbor_state_t *zse = ctxt->writer->zs;
	zcbor_state_t *zsd = ctxt->reader->zs;
	uint64_t offset = UINT64_MAX;
	uint64_t size = UINT64_MAX;
	struct zcbor_string path = {0};
	struct zcbor_string data = {0};
	char name[SCRIPT_FS_NAME_MAX + 1];
	size_t decoded;
	int rc;

	struct zcbor_map_decode_key_val keys[] = {
		ZCBOR_MAP_DECODE_KEY_DECODER("off", zcbor_uint64_decode, &offset),
		ZCBOR_MAP_DECODE_KEY_DECODER("data", zcbor_bstr_decode, &data),
		ZCBOR_MAP_DECODE_KEY_DECODER("name", zcbor_tstr_decode, &path),
		ZCBOR_MAP_DECODE_KEY_DECODER("len", zcbor_uint64_decode, &size),
	};

	if (zcbor_map_decode_bulk(zsd, keys, ARRAY_SIZE(keys), &decoded) != 0 ||
	    offset == UINT64_MAX || (offset == 0 && size == UINT64_MAX)) {
		return MGMT_ERR_EINVAL;
	}
	if (!script_of_path(&path, name)) {
		return fail(zse, FS_MGMT_ERR_FILE_INVALID_NAME);
	}

	if (offset == 0) {
		/* The data of two uploads must not mix. */
		if (active()) {
			return MGMT_ERR_EBUSY;
		}
		if (size == 0) {
			return fail(zse, FS_MGMT_ERR_FILE_EMPTY);
		}
		if (size > CONFIG_SCRIPT_FS_MAX_SIZE) {
			return MGMT_ERR_ENOMEM;
		}
		if (data.len > size) {
			return MGMT_ERR_EINVAL;
		}
		if (begin(name, ctxt->smpt, size) != 0) {
			return fail(zse, FS_MGMT_ERR_FILE_OPEN_FAILED);
		}
	} else if (strcmp(name, upload.name) != 0 || ctxt->smpt != upload.transport ||
		   (!active() && !upload.complete)) {
		/* For example after a reset of the device, or after a long pause */
		return fail(zse, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
	} else if (is_last_data(offset, &data)) {
		/* The last answer got lost. A complete script must still be there. */
		return (upload.busy || script_fs_exists(name))
			       ? proceed(zse, upload.offset)
			       : fail(zse, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
	} else if (upload.complete || offset != upload.offset) {
		return fail(zse, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
	} else if (data.len > upload.size - upload.offset) {
		discard();
		return MGMT_ERR_EINVAL;
	}

	rc = append(&data);
	if (rc != 0) {
		discard();
		return fail(zse, FS_MGMT_ERR_FILE_WRITE_FAILED);
	}

	return proceed(zse, upload.offset);
}

static const struct mgmt_handler handlers[] = {
	[FS_MGMT_ID_FILE] = {.mh_read = NULL, .mh_write = cmd_upload},
};

static struct mgmt_group group = {
	.mg_handlers = handlers,
	.mg_handlers_count = ARRAY_SIZE(handlers),
	.mg_group_id = MGMT_GROUP_ID_FS,
};

#ifdef CONFIG_SCRIPT_MCUMGR_NO_RESET
/* The group of the operating system has a command that resets the device. */
static enum mgmt_cb_return refuse_reset(uint32_t event, enum mgmt_cb_return prev_status,
					int32_t *rc, uint16_t *group_id, bool *abort_more,
					void *data, size_t data_size)
{
	ARG_UNUSED(event);
	ARG_UNUSED(prev_status);
	ARG_UNUSED(group_id);
	ARG_UNUSED(abort_more);
	ARG_UNUSED(data);
	ARG_UNUSED(data_size);

	*rc = MGMT_ERR_EACCESSDENIED;

	return MGMT_CB_ERROR_RC;
}

static struct mgmt_callback reset_callback = {
	.callback = refuse_reset,
	.event_id = MGMT_EVT_OP_OS_MGMT_RESET,
};
#endif

static void register_group(void)
{
	mgmt_register_group(&group);
#ifdef CONFIG_SCRIPT_MCUMGR_NO_RESET
	mgmt_callback_register(&reset_callback);
#endif
}

MCUMGR_HANDLER_DEFINE(script_mcumgr, register_group);
