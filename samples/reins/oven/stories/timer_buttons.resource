# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    How a cook uses the timer page with buttons, see CONFIG_OVEN_PAGE_TIMER_BUTTONS.

*** Keywords ***
The cook sets the baking time on the timer page to ${minutes} min
    Page Should Be    oven/timer
    ${now} =    The Baking Time On The Display
    ${button} =    Set Variable If    ${minutes} > ${now}    id:longer    id:shorter
    # From 120 min to 1 min, the cook needs 31 steps.
    # Above 10 min, the buttons only reach multiples of 5 min.
    WHILE    ${now} != ${minutes}    limit=31
    ...    on_limit_message=The buttons cannot set ${minutes} min, above 10 min they only reach multiples of 5 min.
        Choose    ${button}
        ${now} =    The Baking Time On The Display
    END

The cook can go on to set the baking time of ${minutes} min
    Element Should Show    id:baking-time    ${minutes} min
    ${screen} =    Get Screen
    ${focused} =    Evaluate    [e.get('id') for e in $screen['elements'] if e.get('focused')]
    Should Be Equal    ${focused}[0]    longer

The Baking Time On The Display
    ${screen} =    Get Screen
    ${minutes} =    Evaluate
    ...    [int(e['text'].split()[0]) for e in $screen['elements'] if e.get('id') == 'baking-time'][0]
    RETURN    ${minutes}
