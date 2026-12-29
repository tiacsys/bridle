/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The input of the prompt. Another thread puts the bytes of a console into a queue. The
 * thread of the engine takes them from there and edits the line. Thus the console can
 * deliver Ctrl+C while the engine runs the last input.
 */

#include <ctype.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>

#include <bridle/script/script.h>

#include "script_backend.h"

#define CTRL_C    0x03
#define CTRL_D    0x04
#define BACKSPACE 0x08
#define CTRL_U    0x15
#define ESC       0x1b
#define DEL       0x7f

/* After Ctrl+C or a failed input, a paste is complete if no byte comes during this time. */
#define IDLE_TIME K_MSEC(50)

RING_BUF_DECLARE(queue, CONFIG_SCRIPT_REPL_QUEUE_SIZE);
static struct k_spinlock queue_lock;
static bool cancelled;
static bool lost;

static script_repl_write_t console;

/* Only the thread of the engine uses these variables. */
static char input[CONFIG_SCRIPT_REPL_INPUT_SIZE];
/* Bytes of the complete lines in input, each ends with "\n" */
static size_t complete;
/* All bytes in input */
static size_t used;
static enum {
	ESCAPE_NONE,
	ESCAPE_START,
	ESCAPE_SEQUENCE,
} escape;
static bool after_return;
static char echo[33];
static size_t echo_size;

/* The last lines, each ends with "\0". The newest line is at the end. */
static char history[CONFIG_SCRIPT_REPL_HISTORY_SIZE];
/* Start of the line that the user selected, or the size of the history */
static size_t selected;

const struct script script_repl_script = {.name = "repl"};

void script_repl_open(script_repl_write_t write)
{
	K_SPINLOCK(&queue_lock) {
		ring_buf_reset(&queue);
		cancelled = false;
		lost = false;
	}
	console = write;
}

bool script_repl_is_open(void)
{
	return console != NULL;
}

void script_repl_input(const uint8_t *data, size_t size)
{
	if (script_running() == NULL || !script_repl_is_open()) {
		return;
	}

	K_SPINLOCK(&queue_lock) {
		for (size_t i = 0; i < size; i++) {
			if (data[i] == CTRL_C) {
				ring_buf_reset(&queue);
				cancelled = true;
			} else if (ring_buf_put(&queue, &data[i], 1) == 0) {
				lost = true;
			}
		}
	}
	script_wake();
}

bool script_repl_cancelled(void)
{
	return cancelled;
}

static size_t take_queue(uint8_t *data, size_t size)
{
	size_t count = 0;

	K_SPINLOCK(&queue_lock) {
		count = ring_buf_get(&queue, data, size);
	}

	return count;
}

void script_repl_drop_input(void)
{
	uint8_t data[16];
	bool idle = false;

	/* script_wait() can return early. */
	while (!idle) {
		k_timepoint_t end = sys_timepoint_calc(IDLE_TIME);

		idle = true;
		while (idle && !sys_timepoint_expired(end)) {
			script_wait(sys_timepoint_timeout(end));
			while (take_queue(data, sizeof(data)) > 0) {
				idle = false;
			}
		}
		if (script_end_requested()) {
			return;
		}
	}
}

/* Characters of the user go to the console in groups. This is much faster for a paste. */
static void write_echo(void)
{
	if (echo_size > 0) {
		echo[echo_size] = '\0';
		echo_size = 0;
		console(echo);
	}
}

static void write_text(const char *text)
{
	write_echo();
	console(text);
}

/*
 * After text that Lua cannot load, the next lines can be the rest of a function. They must
 * not run alone, and nobody knows when the last one comes. A paste contains no Ctrl+C.
 */
void script_repl_lock(void)
{
	uint8_t data[16];

	write_text("the prompt ignores all input until you press Ctrl+C\n");
	while (!script_must_end()) {
		script_wait(K_FOREVER);
		while (take_queue(data, sizeof(data)) > 0) {
		}
	}
}

/* Remove a number of characters from the console. */
static void erase(size_t count)
{
	while (count-- > 0) {
		write_text("\b \b");
	}
}

/* True for all bytes of a UTF-8 character except the first one */
static bool is_continuation(char byte)
{
	return ((uint8_t)byte & 0xc0) == 0x80;
}

static void remove_character(void)
{
	if (used == complete) {
		return;
	}
	do {
		used--;
	} while (used > complete && is_continuation(input[used]));
	erase(1);
}

static void remove_line(void)
{
	size_t count = 0;

	for (size_t i = complete; i < used; i++) {
		count += !is_continuation(input[i]);
	}
	erase(count);
	used = complete;
}

static void save_history(void)
{
	size_t size = used - complete + 1;
	size_t old;

	selected = sizeof(history);
	if (size == 1 || size > sizeof(history)) {
		return;
	}

	/* The first line in the history can be incomplete. */
	old = sizeof(history) - size;
	memmove(history, &history[size], old);
	memcpy(&history[old], &input[complete], size - 1);
	history[sizeof(history) - 1] = '\0';
}

/* Replace the line with an older or a newer one from the history. */
static void use_history(bool older)
{
	size_t start = selected;
	size_t length;

	if (older) {
		if (start < 2) {
			return;
		}
		start -= 1;
		while (start > 0 && history[start - 1] != '\0') {
			start--;
		}
		/* Without a "\0" before it, the line is incomplete or empty. */
		if (start == 0 || history[start] == '\0') {
			return;
		}
	} else if (start < sizeof(history)) {
		start += strlen(&history[start]) + 1;
	}

	remove_line();
	selected = start;
	if (start < sizeof(history)) {
		length = strlen(&history[start]);
		if (used + length + 2 > sizeof(input)) {
			return;
		}
		strcpy(&input[used], &history[start]);
		write_text(&input[used]);
		used += length;
	}
}

/* Returns false if there is no space for the character. */
static bool add_character(char byte)
{
	/* Keep space for "\n" and "\0". */
	if (used + 2 >= sizeof(input)) {
		return false;
	}
	input[used++] = byte;
	echo[echo_size++] = byte == '\t' ? ' ' : byte;
	if (echo_size + 1 == sizeof(echo)) {
		write_echo();
	}

	return true;
}

enum event {
	EVENT_NONE,
	EVENT_LINE,
	EVENT_LEAVE,
	EVENT_FULL,
};

static enum event handle_byte(char byte)
{
	bool line_feed = byte == '\n' && after_return;

	after_return = byte == '\r';
	if (escape == ESCAPE_START && (byte == '[' || byte == 'O')) {
		escape = ESCAPE_SEQUENCE;
		return EVENT_NONE;
	}
	/* A sequence contains only ASCII characters. Another byte is a new key. */
	if (escape == ESCAPE_SEQUENCE && byte >= ' ' && byte <= '~') {
		/* Letters and "~" end a sequence. */
		if (byte >= '@' && byte <= '~') {
			escape = ESCAPE_NONE;
		}
		if (byte == 'A' || byte == 'B') {
			use_history(byte == 'A');
		}
		return EVENT_NONE;
	}
	escape = ESCAPE_NONE;

	switch (byte) {
	case '\r':
	case '\n':
		return line_feed ? EVENT_NONE : EVENT_LINE;
	case CTRL_D:
		return used == complete ? EVENT_LEAVE : EVENT_NONE;
	case BACKSPACE:
	case DEL:
		remove_character();
		return EVENT_NONE;
	case CTRL_U:
		remove_line();
		return EVENT_NONE;
	case ESC:
		escape = ESCAPE_START;
		return EVENT_NONE;
	default:
		if (iscntrl((uint8_t)byte) != 0 && byte != '\t') {
			return EVENT_NONE;
		}
		return add_character(byte) ? EVENT_NONE : EVENT_FULL;
	}
}

/* After Ctrl+C, forget the current input and all that follows directly. */
static void restart(const char *prompt)
{
	write_text("^C\n");
	script_repl_drop_input();
	K_SPINLOCK(&queue_lock) {
		cancelled = false;
		lost = false;
	}
	complete = 0;
	used = 0;
	escape = ESCAPE_NONE;
	write_text(prompt);
}

const char *script_repl_read(bool more, const char *prompt, const char *next_prompt, size_t *size)
{
	if (!more) {
		complete = 0;
		used = 0;
	}
	selected = sizeof(history);
	if (cancelled) {
		restart(prompt);
	} else {
		write_text(more ? next_prompt : prompt);
	}

	while (true) {
		enum event event = EVENT_NONE;
		uint8_t byte;

		if (cancelled) {
			restart(prompt);
		}
		if (script_must_end()) {
			write_text("\n");
			return NULL;
		}
		if (lost) {
			write_text("\nthe input is too fast\n");
			script_repl_lock();
			continue;
		}
		if (take_queue(&byte, 1) == 0) {
			write_echo();
			script_wait(K_FOREVER);
			continue;
		}

		event = handle_byte((char)byte);
		if (event == EVENT_LEAVE) {
			write_text("\n");
			return NULL;
		}
		if (event == EVENT_FULL) {
			write_text("\nthe input is too long\n");
			script_repl_lock();
		}
		if (event == EVENT_LINE) {
			write_text("\n");
			save_history();
			input[used++] = '\n';
			complete = used;
			*size = used;
			return input;
		}
	}
}
