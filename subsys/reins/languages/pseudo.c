/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * An artificial language. REINS_TEXT_DEFINE() makes its translations. The Unicode CLDR has no code
 * for it, but some systems use "qps-ploc", from the range for private use.
 */

#include <bridle/reins/language.h>

REINS_LANGUAGE_DEFINE(qps_ploc, "[Artificial~~~~]");
