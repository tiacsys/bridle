# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a user does with the apps of a device that has only a touch panel.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The User Finds The Way Back From The Second Page Of An App
    Given the user is in the launcher
    And the launcher has no button that leads back
    When the user opens the lamp app from the launcher
    And the user opens the brightness page from the main page of the lamp app
    And the user selects back on the brightness page and returns to the main page
    And the user selects back on the main page and returns to the launcher
    Then the user is in the launcher

*** Keywords ***
The user is in the launcher
    Page Should Be    launcher/main

The launcher has no button that leads back
    Page Should Be    launcher/main
    Screen Should Not Show    id:back

The user opens the ${app} app from the launcher
    Page Should Be    launcher/main
    Choose    id:${app}
    Page Should Be    ${app}/main

The user opens the ${page} page from the main page of the lamp app
    Page Should Be    lamp/main
    Choose    id:${page}
    Page Should Be    lamp/${page}

The user selects back on the ${page} page and returns to the main page
    Page Should Be    lamp/${page}
    Choose    id:back
    Page Should Be    lamp/main

The user selects back on the main page and returns to the launcher
    Page Should Be    lamp/main
    Choose    id:back
    Page Should Be    launcher/main
