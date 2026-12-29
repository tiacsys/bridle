# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    How a cook uses the timer page with a slider, see CONFIG_OVEN_PAGE_TIMER_SLIDER.

*** Keywords ***
The cook sets the baking time on the timer page to ${minutes} min
    Page Should Be    oven/timer
    Set Value    id:baking-time-control    ${minutes}

The cook can go on to set the baking time of ${minutes} min
    Element Should Show    id:baking-time-control    ${minutes}
    ${screen} =    Get Screen
    ${focused} =    Evaluate    [e.get('id') for e in $screen['elements'] if e.get('focused')]
    Should Be Equal    ${focused}[0]    baking-time-control
