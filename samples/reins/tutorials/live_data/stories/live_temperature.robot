# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a user does with the app of the tutorial "Show live data".
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Main Page Shows How The Oven Heats Up To The Target Temperature
    Given the cook is on the main page
    And the target temperature on the main page is 180 °C
    When the cook raises the target temperature on the main page to 190 °C
    Then the oven temperature on the main page rises to 190 °C

The Oven Heats Up While The Cook Is On The Baking Time Page
    Given the cook is on the main page
    When the cook opens the baking time page from the main page
    And the cook stays on the baking time page for a while
    And the cook goes back from the baking time page to the main page
    Then the oven temperature on the main page is higher than before

*** Keywords ***
The cook is on the main page
    Page Should Be    bake/main

The target temperature on the main page is ${temperature}
    Page Should Be    bake/main
    Element Should Show    id:target    Target ${temperature}

The cook raises the target temperature on the main page to ${temperature}
    Choose    id:hotter
    The target temperature on the main page is ${temperature}

The oven temperature on the main page rises to ${temperature}
    Page Should Be    bake/main
    # The simulated heater needs 17 seconds from 20 °C to 190 °C.
    Element Should Show    id:temperature    ${temperature}    within=40s

The cook opens the baking time page from the main page
    ${temperature} =    Oven Temperature
    Set Test Variable    ${BEFORE}    ${temperature}
    Choose    Time
    Page Should Be    bake/time

The cook stays on the baking time page for a while
    # The heater changes the temperature twice per second.
    Sleep    3s

The cook goes back from the baking time page to the main page
    Page Should Be    bake/time
    Go Back To    bake/main

The oven temperature on the main page is higher than before
    Page Should Be    bake/main
    # At least four steps of 5 °C in 3 seconds
    ${temperature} =    Oven Temperature
    Should Be True    ${temperature} >= ${BEFORE} + 20

Oven Temperature
    ${screen} =    Get Screen
    ${temperatures} =    Evaluate
    ...    [int(e['text'].split()[0]) for e in $screen['elements'] if e.get('id') == 'temperature']
    RETURN    ${temperatures}[0]
