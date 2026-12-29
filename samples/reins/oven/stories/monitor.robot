# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a cook sees in the Monitor app while the oven works.
Resource         ${BUILD_DIR}/reins.resource
Resource         timer_${TIMER_PAGE}.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Variables ***
# The version of the timer page in the image, "slider" or "buttons"
${TIMER_PAGE}    slider

*** Test Cases ***
The Cook Opens Monitor From The Launcher And Sees The Temperature Rise
    Given the cook is in the launcher
    When the cook opens the Monitor app from the launcher
    And the cook watches the temperature in the Monitor app rise to 100 °C
    Then the cook has seen the temperature in the Monitor app rise in small steps
    And the Monitor app tells that the oven is Heating

The Cook Returns From Monitor To The Launcher
    Given the cook is in the launcher
    When the cook opens the Monitor app from the launcher
    And the cook goes home from the Monitor app to the launcher
    Then the cook is in the launcher

The Alarm Reaches The Cook In The Monitor App
    Given the cook has started to bake for 2 min
    And the cook is in the Monitor app
    When the baking time is over
    Then the oven tells the cook that the baking time of 2 min is over
    And the cook cannot go home before the cook has answered
    And the cook answers the alarm and sees the Monitor app again

*** Keywords ***
The cook is in the launcher
    Page Should Be    launcher/main

The cook opens the Monitor app from the launcher
    Page Should Be    launcher/main
    Choose    id:monitor
    Page Should Be    monitor/main

The cook watches the temperature in the Monitor app rise to ${temperature}
    Page Should Be    monitor/main
    # The simulated heater needs 8 seconds from 20 °C to 100 °C.
    ${screens} =    Watch Screen Until Element Shows    id:temperature    ${temperature}
    ...    within=20s
    Set Test Variable    ${SEEN}    ${screens}

The cook has seen the temperature in the Monitor app rise in small steps
    # The heater changes by 2 °C at a time. Larger steps mean that the display lags behind.
    ${temperatures} =    Evaluate
    ...    [int(e['text'].split()[0]) for s in $SEEN for e in s['elements'] if e.get('id') == 'temperature']
    ${steps} =    Evaluate    [b - a for a, b in zip($temperatures, $temperatures[1:])]
    Should Be True    len($steps) > 10 and all(0 < step <= 10 for step in $steps)
    ...    The cook saw these temperatures: ${temperatures}

The Monitor app tells that the oven is ${state}
    Page Should Be    monitor/main
    Element Should Show    id:state    ${state}

The cook goes home from the Monitor app to the launcher
    Page Should Be    monitor/main
    Trigger Action    home
    Page Should Be    launcher/main

The cook has started to bake for ${minutes} min
    Open Page    oven/timer
    The cook sets the baking time on the timer page to ${minutes} min
    Choose    id:start
    Page Should Be    oven/main

The cook is in the Monitor app
    Open Page    monitor/main

The baking time is over
    Page Should Be    monitor/main
    Dialog Should Be Open    message    of=system    within=60s

The oven tells the cook that the baking time of ${minutes} min is over
    Screen Should Show    The baking time of ${minutes} minutes is over.

The cook cannot go home before the cook has answered
    Trigger Action    home
    Page Should Be    monitor/main
    Dialog Should Be Open    message    of=system

The cook answers the alarm and sees the Monitor app again
    Choose    OK
    No Dialog Should Be Open
    Page Should Be    monitor/main
