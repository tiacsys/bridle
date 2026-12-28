# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a cook sees in the Monitor app while the oven works.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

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
