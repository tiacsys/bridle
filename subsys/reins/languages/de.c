/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * German, and the German texts of Reins itself. The apps of Reins and the products have their
 * translations next to their texts.
 *
 * German speaks to the user without "Sie" where possible, and is short, because the buttons
 * are small.
 */

#include <bridle/reins/language.h>

REINS_LANGUAGE_DEFINE(de, "Deutsch");

#ifdef CONFIG_REINS_DIALOG
REINS_TRANSLATION_DEFINE(de, reins_dialog_ok, "OK");
REINS_TRANSLATION_DEFINE(de, reins_dialog_yes, "Ja");
REINS_TRANSLATION_DEFINE(de, reins_dialog_no, "Nein");
REINS_TRANSLATION_DEFINE(de, reins_dialog_cancel, "Abbrechen");
#endif
