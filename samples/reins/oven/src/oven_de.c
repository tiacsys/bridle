/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The German texts of the oven and of Monitor, next to the apps that they belong to */

#include <bridle/reins/language.h>

#ifdef CONFIG_OVEN
REINS_TRANSLATION_DEFINE(de, oven_title, "Ofen");
REINS_TRANSLATION_DEFINE(de, timer_title, "Timer");
REINS_TRANSLATION_DEFINE(de, oven_start, "Start");
REINS_TRANSLATION_DEFINE(de, oven_stop, "Stopp");
REINS_TRANSLATION_DEFINE(de, oven_back, "Zurück");
REINS_TRANSLATION_DEFINE(de, oven_target, "Ziel %d °C");
REINS_TRANSLATION_DEFINE(de, oven_left, "Noch %d min");
REINS_TRANSLATION_DEFINE(de, stop_title, "Backen beenden?");
REINS_TRANSLATION_DEFINE(de, stop_text, "Die restliche Zeit geht verloren.");
REINS_TRANSLATION_DEFINE(de, stop_yes, "Ja");
REINS_TRANSLATION_DEFINE(de, stop_no, "Nein");

/* The alarm */
REINS_TRANSLATION_DEFINE(de, alarm_title, "Ofen");
REINS_TRANSLATION_PLURAL_DEFINE(de, alarm_over, .one = "Die Backzeit von einer Minute ist um.",
				.other = "Die Backzeit von %d Minuten ist um.");
#endif

#ifdef CONFIG_MONITOR
REINS_TRANSLATION_DEFINE(de, monitor_title, "Monitor");
REINS_TRANSLATION_DEFINE(de, monitor_off, "Aus");
REINS_TRANSLATION_DEFINE(de, monitor_heating, "Heizt");
REINS_TRANSLATION_DEFINE(de, monitor_holding, "Hält");
REINS_TRANSLATION_DEFINE(de, monitor_cooling, "Kühlt");
REINS_TRANSLATION_DEFINE(de, monitor_past, "vor 60 s");
REINS_TRANSLATION_DEFINE(de, monitor_now, "Jetzt");
#endif
