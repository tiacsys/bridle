/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_

#include <stdbool.h>

/**
 * @brief Check the configuration of the image
 *
 * Logs every error, not only the first one.
 *
 * @retval 0       No errors
 * @retval -ENOENT The home page or the default page of an app is missing
 * @retval -EINVAL A page has no open callback
 */
int reins_registry_check(void);

/** @brief Whether Reins has started, false if the configuration has an error */
bool reins_is_running(void);

#endif /* BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_ */
