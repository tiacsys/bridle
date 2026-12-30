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
 * @brief Read a script from its file and start it with values for its parameters
 *
 * As script_fs_start(), and the values as for script_start_params().
 *
 * @param name Name of the script
 * @param params The values, or NULL without values
 * @param count Number of values
 * @param[out] number Number of the run, or NULL
 * @return as script_fs_start() and script_start_params(). The values are checked first, so
 *         -EINVAL, -ENAMETOOLONG, -E2BIG, -ENOSPC and -ENOTSUP are about them.
 */
int script_fs_start_params(const char *name, const struct script_param *params, size_t count,
			   uint32_t *number);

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
 * @brief Remove the file of a script
 *
 * The function does not ask if the script runs. A script that runs does not change, because
 * the engine has its text in memory. A script of the firmware with the same name is visible
 * again.
 *
 * @param name Name of the script
 * @retval 0 The file is removed.
 * @retval -ENOENT There is no file for this name, or the name is not valid.
 * @return another negative errno code if the file system cannot remove the file
 */
int script_fs_remove(const char *name);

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
