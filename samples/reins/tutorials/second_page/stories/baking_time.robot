# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a user does with the app of the tutorial "A second page".
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Baking Time Survives Going Back To The Main Page
    Given the cook is on the baking time page
    And the baking time is 30 min
    When the cook makes the baking time 5 minutes longer
    And the cook goes back to the main page
    And the cook opens the baking time page from the main page again
    Then the baking time is 35 min

*** Keywords ***
The cook is on the baking time page
    Open Page    bake/time

The baking time is ${time}
    Page Should Be    bake/time
    Element Should Show    id:baking-time    ${time}

The cook makes the baking time 5 minutes longer
    Page Should Be    bake/time
    Choose    id:longer

The cook goes back to the main page
    Go Back To    bake/main

The cook opens the baking time page from the main page${again:( again)?}
    Page Should Be    bake/main
    Choose    id:open-time
    Page Should Be    bake/time
