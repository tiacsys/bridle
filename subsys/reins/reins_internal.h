/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_
#define BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_

/**
 * @brief Check the configuration of the image
 *
 * Logs every error, not only the first one.
 *
 * @retval 0       No errors
 * @retval -ENOENT The home page or the default page of an app is missing
 * @retval -EINVAL A page has no open callback
 * @retval -EEXIST Two actions have the same code
 */
int reins_registry_check(void);

/**
 * @brief Is a page change waiting?
 *
 * If so, it is in the work queue afterwards. Work that has to come after it only needs to
 * submit itself again.
 */
bool reins_core_page_change_first(void);

#ifdef CONFIG_REINS_INPUT

/**
 * @brief Start to pass input events to the backend
 *
 * Call this when the backend is ready. Until then, all events are ignored.
 */
void reins_input_start(void);

#else

static inline void reins_input_start(void)
{
}

#endif /* CONFIG_REINS_INPUT */

#endif /* BRIDLE_SUBSYS_REINS_REINS_INTERNAL_H_ */
