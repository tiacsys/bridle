/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Scripts in files
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_SCRIPT_FS_H_
#define BRIDLE_INCLUDE_BRIDLE_SCRIPT_FS_H_

#include <stdbool.h>

#include <bridle/script/script.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run scripts from files
 * @defgroup script_fs Scripts in files
 * @ingroup script
 * @{
 */

/** @brief Maximum length of the name of a script in a file */
#define SCRIPT_FS_NAME_MAX 32

/**
 * @brief Check the name of a script
 *
 * A name has 1 to @ref SCRIPT_FS_NAME_MAX characters: letters, digits, "_",
 * "-" and ".". The first character is not ".".
 *
 * @param name The name
 * @return true if a file can have a script with this name
 */
bool script_fs_name_is_valid(const char *name);

/**
 * @brief Find the file of a script
 *
 * @param name Name of the script
 * @return true if the folder of the scripts has a file for this name
 */
bool script_fs_exists(const char *name);

/**
 * @brief Call a function for each script in a file
 *
 * @param function The function. It gets the name of the script.
 * @param user_data Value for the function
 * @retval 0 The folder was read, or there is no folder.
 */
int script_fs_foreach(void (*function)(const char *name, void *user_data), void *user_data);

/**
 * @brief Read a script from its file and start it
 *
 * The engine copies the complete file into memory first. A change of the file
 * has no effect on the running script.
 *
 * The struct script of the report is valid until the second next start of a
 * script from a file. So a listener can start the next file.
 *
 * @param name Name of the script
 * @retval 0 The script starts.
 * @retval -ENOENT There is no file for this name.
 * @retval -EBUSY Another script runs.
 * @retval -EFBIG The file is larger than CONFIG_SCRIPT_FS_MAX_SIZE.
 * @retval -ENODATA The file is empty.
 */
int script_fs_start(const char *name);

/**
 * @brief Move a complete file into the folder of the scripts
 *
 * Use this function for a transfer: write the script to another file first,
 * and call this function when the file is complete. The engine then sees the
 * old script or the new script, and never a part of a script. The new script
 * replaces an old script of the same name in one step, if the file system can
 * do this. littlefs can.
 *
 * The function creates the folder of the scripts if necessary. It does not
 * remove the file if it fails.
 *
 * @param path The complete file, on the same file system as the folder
 * @param name Name of the script
 * @retval 0 The script is in the folder.
 * @retval -EINVAL The name is not valid.
 * @retval -EFBIG The file is larger than CONFIG_SCRIPT_FS_MAX_SIZE.
 * @retval -ENODATA The file is empty.
 */
int script_fs_install(const char *path, const char *name);

/**
 * @brief Check if a script comes from a file
 *
 * @param script The script
 * @return true if script_fs_start() started this script
 */
bool script_fs_is_file(const struct script *script);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_SCRIPT_FS_H_ */
