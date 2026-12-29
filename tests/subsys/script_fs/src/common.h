/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stddef.h>

#include <bridle/script/fs.h>

#define FOLDER CONFIG_SCRIPT_FS_PATH

/* The output of the script, one line after the other */
extern char output[256];
extern char message[128];

void write_file(const char *path, const char *text, size_t size);
void write_text(const char *path, const char *text);
/* Number of bytes that the file has, or a negative error */
int read_text(const char *path, char *text, size_t size);
/* Remove all files of the folder of the scripts */
void clean(void);
/* The names of the scripts that ended, one after the other */
extern char ended[64];
/* If not NULL, a listener starts this file at the next end of a script. */
extern const char *chain;

/* Wait for the end of the script and return its result */
enum script_result wait_end(void);
/* Run the script of a file, check that it is done, and return its output. */
const char *run_file(const char *name);
