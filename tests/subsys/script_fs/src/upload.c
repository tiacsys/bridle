/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The upload with MCUmgr. The test sends the packets of a client through the
 * dummy transport of MCUmgr.
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/mgmt/mcumgr/grp/fs_mgmt/fs_mgmt.h>
#include <zephyr/mgmt/mcumgr/grp/os_mgmt/os_mgmt.h>
#include <zephyr/mgmt/mcumgr/mgmt/mgmt.h>
#include <zephyr/mgmt/mcumgr/smp/smp.h>
#include <zephyr/mgmt/mcumgr/transport/smp_dummy.h>
#include <zephyr/mgmt/mcumgr/transport/smp_raw_dummy.h>
#include <zephyr/net_buf.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/ztest.h>

#include <zcbor_common.h>
#include <zcbor_decode.h>
#include <zcbor_encode.h>

#include <mgmt/mcumgr/transport/smp_internal.h>

#include "common.h"

FS_FSTAB_DECLARE_ENTRY(DT_PATH(fstab, lfs));

#define SCRIPT_PATH FOLDER "/blink.lua"
#define CHUNK       128
#define OLD         "print('old')"
/* Time without data after which an upload ends */
#define PAUSE       K_MSEC(CONFIG_SCRIPT_MCUMGR_IDLE_TIMEOUT_MS + 50)

/* The answer of the device */
struct answer {
	/* Error of the SMP protocol, or MGMT_ERR_EOK */
	int rc;
	/* Error of the file system group, or 0 */
	int group_rc;
	/* The offset, or -1 */
	int off;
};

static char script[2048];
static char junk[1024];

/* Read the answer: {"off": n}, {"rc": n} or {"err": {"group": 8, "rc": n}} */
static struct answer parse(const uint8_t *data, size_t size)
{
	struct answer answer = {.off = -1};
	struct zcbor_string key;
	uint32_t value;

	ZCBOR_STATE_D(state, 3, data, size, 1, 0);

	zassert_true(zcbor_map_start_decode(state));
	while (zcbor_tstr_decode(state, &key)) {
		if (key.len == 3 && memcmp(key.value, "err", 3) == 0) {
			zassert_true(zcbor_map_start_decode(state));
			while (zcbor_tstr_decode(state, &key)) {
				zassert_true(zcbor_uint32_decode(state, &value));
				if (key.len == 2) {
					answer.group_rc = value;
				}
			}
			zassert_true(zcbor_map_end_decode(state));
			continue;
		}
		zassert_true(zcbor_uint32_decode(state, &value));
		if (key.len == 2) {
			answer.rc = value;
		} else if (key.len == 3) {
			answer.off = value;
		}
	}

	return answer;
}

/* The next request goes through another transport. */
static bool second_transport;

/* Send one command and wait for the answer. */
static struct answer request(uint16_t group, uint8_t op, uint8_t id, const uint8_t *payload,
			     size_t size)
{
	static uint8_t packet[384];
	static uint8_t sequence;
	struct smp_hdr *header = (struct smp_hdr *)packet;
	struct net_buf *reply;
	struct answer answer;

	zassert_true(sizeof(*header) + size <= sizeof(packet));
	*header = (struct smp_hdr){
		.nh_op = op,
		.nh_version = SMP_MCUMGR_VERSION_2,
		.nh_len = sys_cpu_to_be16(size),
		.nh_group = sys_cpu_to_be16(group),
		.nh_seq = sequence++,
		.nh_id = id,
	};
	memcpy(&packet[sizeof(*header)], payload, size);

	if (second_transport) {
		smp_dummy_enable();
		smp_dummy_clear_state();
		(void)smp_dummy_tx_pkt(packet, sizeof(*header) + size);
		smp_dummy_add_data();
		zassert_true(smp_dummy_wait_for_data(5), "no answer");
		reply = smp_dummy_get_outgoing();
		smp_dummy_disable();
	} else {
		smp_raw_dummy_enable();
		smp_raw_dummy_clear_state();
		(void)smp_raw_dummy_tx_pkt(packet, sizeof(*header) + size);
		smp_raw_dummy_add_data();
		zassert_true(smp_raw_dummy_wait_for_data(5), "no answer");
		reply = smp_raw_dummy_get_outgoing();
		smp_raw_dummy_disable();
	}
	zassert_not_null(reply);

	answer = parse(&reply->data[sizeof(*header)], reply->len - sizeof(*header));
	net_buf_unref(reply);

	return answer;
}

/* The packet of "file upload". A client sends "len" only with the offset 0. */
static struct answer send(const char *path, const char *data, size_t total, size_t offset,
			  size_t count)
{
	uint8_t payload[320];

	ZCBOR_STATE_E(state, 2, payload, sizeof(payload), 1);

	zassert_true(zcbor_map_start_encode(state, 4) && zcbor_tstr_put_lit(state, "off") &&
		     zcbor_uint32_put(state, offset) && zcbor_tstr_put_lit(state, "data") &&
		     zcbor_bstr_encode_ptr(state, &data[offset], count) &&
		     zcbor_tstr_put_lit(state, "name") && zcbor_tstr_put_term(state, path, 128));
	if (offset == 0) {
		zassert_true(zcbor_tstr_put_lit(state, "len") && zcbor_uint32_put(state, total));
	}
	zassert_true(zcbor_map_end_encode(state, 4));

	return request(MGMT_GROUP_ID_FS, MGMT_OP_WRITE, FS_MGMT_ID_FILE, payload,
		       state->payload - payload);
}

/*
 * Send the first bytes of a text, as a client does. Stop after "stop" bytes.
 * Return the last answer.
 */
static struct answer upload(const char *text, size_t total, size_t chunk, size_t stop)
{
	struct answer answer = {0};
	size_t offset = 0;

	while (offset < stop) {
		answer = send(SCRIPT_PATH, text, total, offset, MIN(chunk, total - offset));
		if (answer.rc != 0 || answer.group_rc != 0) {
			break;
		}
		offset = answer.off;
		if (offset == total) {
			break;
		}
	}

	return answer;
}

static void check_script(const char *expected, size_t size)
{
	static char text[sizeof(script) + 1];

	zassert_equal(read_text(SCRIPT_PATH, text, sizeof(text)), (int)size);
	zassert_mem_equal(text, expected, size);
}

/* A script with numbered lines, so that a wrong part shows */
static size_t make_script(size_t size)
{
	for (size_t i = 0; i < size; i++) {
		script[i] = ' ';
	}
	for (size_t i = 0; i + 32 <= size; i += 32) {
		char line[33];

		snprintf(line, sizeof(line), "-- line %23zu\n", i);
		memcpy(&script[i], line, 32);
	}
	memcpy(script, "print(1)\n--", 11);

	return size;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	clean();
	(void)fs_unlink("/lfs/junk");
	second_transport = false;
	/* The upload of the test before ends. */
	k_sleep(PAUSE);
}

ZTEST_SUITE(script_upload, NULL, NULL, before, NULL, NULL);

ZTEST(script_upload, test_upload_and_replace)
{
	size_t size = make_script(sizeof(script));

	zassert_equal(upload(OLD, strlen(OLD), CHUNK, SIZE_MAX).off, (int)strlen(OLD));
	zassert_str_equal(run_file("blink"), "old\n");

	zassert_equal(upload(script, size, CHUNK, SIZE_MAX).off, (int)size);
	check_script(script, size);
	zassert_str_equal(run_file("blink"), "1\n");
}

ZTEST(script_upload, test_broken_transfers)
{
	size_t size = make_script(sizeof(script));

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);

	for (int i = 0; i < 50; i++) {
		size_t chunk = 1 + sys_rand32_get() % 200;
		size_t stop = 1 + sys_rand32_get() % (size - 200);

		upload(script, size, chunk, stop);
		k_sleep(PAUSE);
		/* The script did not change, and it is the only script. */
		check_script(OLD, strlen(OLD));
		zassert_str_equal(run_file("blink"), "old\n");
	}

	/* The next transfer starts again. No old part is in the result. */
	upload(script, size, CHUNK, size / 2);
	k_sleep(PAUSE);
	zassert_equal(upload(script, size, CHUNK, SIZE_MAX).off, (int)size);
	check_script(script, size);
}

ZTEST(script_upload, test_packet_sent_again)
{
	size_t size = make_script(1024);
	struct answer answer;

	/* The first packet again: it can be another client. */
	send(SCRIPT_PATH, script, size, 0, CHUNK);
	zassert_equal(send(SCRIPT_PATH, script, size, 0, CHUNK).rc, MGMT_ERR_EBUSY);
	/* A packet in the middle again: the answer says where to continue. */
	send(SCRIPT_PATH, script, size, CHUNK, CHUNK);
	answer = send(SCRIPT_PATH, script, size, CHUNK, CHUNK);
	zassert_equal(answer.off, 2 * CHUNK);

	for (size_t offset = 2 * CHUNK; offset < size; offset += CHUNK) {
		send(SCRIPT_PATH, script, size, offset, CHUNK);
	}
	check_script(script, size);

	/* The last packet again */
	answer = send(SCRIPT_PATH, script, size, size - CHUNK, CHUNK);
	zassert_equal(answer.off, (int)size);
	check_script(script, size);

	/* Other content is not the same packet. */
	memset(junk, 'x', sizeof(junk));
	answer = send(SCRIPT_PATH, junk, size, size - CHUNK, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
	/* The script is not there anymore. */
	zassert_ok(fs_unlink(SCRIPT_PATH));
	answer = send(SCRIPT_PATH, script, size, size - CHUNK, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
}

/*
 * Two clients upload the same name and size at the same time. Each sends where
 * the answer of the device says, as smpmgr does.
 */
ZTEST(script_upload, test_two_clients)
{
	static char other[1024];
	size_t size = make_script(sizeof(other));
	struct answer answer = {0};

	memset(other, 'B', sizeof(other));

	zassert_equal(send(SCRIPT_PATH, script, size, 0, CHUNK).off, CHUNK);
	zassert_equal(send(SCRIPT_PATH, other, size, 0, CHUNK).rc, MGMT_ERR_EBUSY);
	for (size_t offset = CHUNK; offset < size; offset = answer.off) {
		answer = send(SCRIPT_PATH, script, size, offset, CHUNK);
		zassert_true(answer.off > 0);
		zassert_equal(send(SCRIPT_PATH, other, size, 0, CHUNK).rc,
			      (answer.off < size) ? MGMT_ERR_EBUSY : MGMT_ERR_EOK);
	}
	check_script(script, size);
}

/* A client that stops for a long time loses its upload. */
ZTEST(script_upload, test_pause)
{
	size_t size = make_script(1024);
	struct answer answer;

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);

	send(SCRIPT_PATH, script, size, 0, CHUNK);
	k_sleep(PAUSE);
	answer = send(SCRIPT_PATH, script, size, CHUNK, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
	check_script(OLD, strlen(OLD));
}

/* Only the transport of the first packet continues an upload. */
ZTEST(script_upload, test_other_transport)
{
	size_t size = make_script(1024);
	struct answer answer;

	send(SCRIPT_PATH, script, size, 0, CHUNK);

	second_transport = true;
	answer = send(SCRIPT_PATH, script, size, CHUNK, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
	zassert_equal(send(SCRIPT_PATH, script, size, 0, CHUNK).rc, MGMT_ERR_EBUSY);

	/* After a pause, it can start an upload. Then the first one cannot continue. */
	k_sleep(PAUSE);
	zassert_equal(send(SCRIPT_PATH, script, size, 0, CHUNK).off, CHUNK);
	second_transport = false;
	answer = send(SCRIPT_PATH, script, size, CHUNK, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);
}

/* The file system can be unmounted between two packets. */
ZTEST(script_upload, test_unmount_during_transfer)
{
	struct fs_mount_t *mount = &FS_FSTAB_ENTRY(DT_PATH(fstab, lfs));
	size_t size = make_script(1024);
	struct answer answer;

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);
	send(SCRIPT_PATH, script, size, 0, CHUNK);

	zassert_ok(fs_unmount(mount));
	answer = send(SCRIPT_PATH, script, size, CHUNK, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_WRITE_FAILED);
	zassert_ok(fs_mount(mount));

	check_script(OLD, strlen(OLD));
	k_sleep(PAUSE);
	zassert_equal(upload(script, size, CHUNK, SIZE_MAX).off, (int)size);
}

ZTEST(script_upload, test_no_reset)
{
	/* An empty map */
	static const uint8_t payload[] = {0xa0};
	struct answer answer;

	answer = request(MGMT_GROUP_ID_OS, MGMT_OP_WRITE, OS_MGMT_ID_RESET, payload,
			 sizeof(payload));
	zassert_equal(answer.rc, MGMT_ERR_EACCESSDENIED);
}

ZTEST(script_upload, test_start_during_transfer)
{
	size_t size = make_script(1024);

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);
	upload(script, size, CHUNK, size / 2);

	zassert_str_equal(run_file("blink"), "old\n");

	/* The transfer continues after the start. */
	for (size_t offset = size / 2; offset < size; offset += CHUNK) {
		send(SCRIPT_PATH, script, size, offset, CHUNK);
	}
	check_script(script, size);
}

ZTEST(script_upload, test_data_without_transfer)
{
	size_t size = make_script(1024);
	struct answer answer;

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);

	/* For example after a reset of the device */
	answer = send(SCRIPT_PATH, script, size, 512, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);

	/* Data for another script during a transfer */
	upload(script, size, CHUNK, size / 2);
	answer = send(FOLDER "/other.lua", script, size, size / 2, CHUNK);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_OFFSET_NOT_VALID);

	check_script(OLD, strlen(OLD));
	zassert_false(script_fs_exists("other"));
}

ZTEST(script_upload, test_sizes)
{
	static char large[CONFIG_SCRIPT_FS_MAX_SIZE + 1];
	struct answer answer;

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);
	memset(large, ' ', sizeof(large));

	answer = send(SCRIPT_PATH, large, sizeof(large), 0, CHUNK);
	zassert_equal(answer.rc, MGMT_ERR_ENOMEM);
	answer = send(SCRIPT_PATH, large, 0, 0, 0);
	zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_EMPTY);
	/* More data than the announced size */
	answer = send(SCRIPT_PATH, large, 10, 0, CHUNK);
	zassert_equal(answer.rc, MGMT_ERR_EINVAL);
	send(SCRIPT_PATH, large, CHUNK + 10, 0, CHUNK);
	answer = send(SCRIPT_PATH, large, CHUNK + 10, CHUNK, CHUNK);
	zassert_equal(answer.rc, MGMT_ERR_EINVAL);

	check_script(OLD, strlen(OLD));
}

/* Fill the file system, then free some space again. */
static void fill(size_t free_kib)
{
	struct fs_file_t file;
	struct fs_statvfs stat;

	(void)fs_unlink("/lfs/junk");
	zassert_ok(fs_statvfs("/lfs", &stat));
	fs_file_t_init(&file);
	zassert_ok(fs_open(&file, "/lfs/junk", FS_O_CREATE | FS_O_WRITE));
	for (size_t i = free_kib; i < stat.f_bfree; i++) {
		if (fs_write(&file, junk, sizeof(junk)) != sizeof(junk)) {
			break;
		}
	}
	zassert_ok(fs_close(&file));
}

/* With each amount of free space: the new script is complete, or the old one stays. */
ZTEST(script_upload, test_full_file_system)
{
	size_t size = make_script(sizeof(script));
	int complete = 0;
	int failed = 0;

	memset(junk, 'j', sizeof(junk));

	for (size_t free_kib = 0; free_kib < 12; free_kib++) {
		struct answer answer;

		(void)fs_unlink("/lfs/junk");
		upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);
		fill(free_kib);

		answer = upload(script, size, CHUNK, SIZE_MAX);
		if (answer.rc == 0 && answer.group_rc == 0) {
			check_script(script, size);
			complete++;
		} else {
			check_script(OLD, strlen(OLD));
			failed++;
		}
	}
	TC_PRINT("complete: %d, failed: %d\n", complete, failed);
	zassert_true(complete > 0 && failed > 0);
}

ZTEST(script_upload, test_outside_of_the_folder)
{
	static const char *const paths[] = {
		"/lfs/x.lua",
		"x.lua",
		FOLDER "/../x.lua",
		FOLDER "/sub/x.lua",
		FOLDER "/..",
		FOLDER "/.x.lua",
		FOLDER "/x.txt",
		FOLDER "/.lua",
		FOLDER ".lua",
		FOLDER "/.upload",
		FOLDER "/a_name_with_more_than_thirty_two_characters.lua",
	};
	struct fs_dirent entry;

	ARRAY_FOR_EACH(paths, i) {
		struct answer answer = send(paths[i], OLD, strlen(OLD), 0, strlen(OLD));

		zassert_equal(answer.group_rc, FS_MGMT_ERR_FILE_INVALID_NAME, "%s", paths[i]);
	}
	zassert_equal(fs_stat("/lfs/x.lua", &entry), -ENOENT);
}

ZTEST(script_upload, test_no_other_command)
{
	/* {"name": "/lfs/scripts/blink.lua"} */
	uint8_t payload[64];

	ZCBOR_STATE_E(state, 2, payload, sizeof(payload), 1);

	upload(OLD, strlen(OLD), CHUNK, SIZE_MAX);
	zassert_true(zcbor_map_start_encode(state, 1) && zcbor_tstr_put_lit(state, "name") &&
		     zcbor_tstr_put_lit(state, SCRIPT_PATH) && zcbor_map_end_encode(state, 1));

	/* Download, status, hash, list of hashes, close */
	zassert_equal(request(MGMT_GROUP_ID_FS, MGMT_OP_READ, FS_MGMT_ID_FILE, payload,
			      state->payload - payload)
			      .rc,
		      MGMT_ERR_ENOTSUP);
	for (uint8_t id = FS_MGMT_ID_STAT; id <= FS_MGMT_ID_OPENED_FILE; id++) {
		zassert_equal(request(MGMT_GROUP_ID_FS, MGMT_OP_READ, id, payload,
				      state->payload - payload)
				      .rc,
			      MGMT_ERR_ENOTSUP, "command %u", id);
		zassert_equal(request(MGMT_GROUP_ID_FS, MGMT_OP_WRITE, id, payload,
				      state->payload - payload)
				      .rc,
			      MGMT_ERR_ENOTSUP, "command %u", id);
	}
}
