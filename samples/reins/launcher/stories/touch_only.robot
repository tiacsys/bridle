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
    When the user opens the lamp app from the launcher
    And the user opens the brightness page from the main page of the lamp app
    And the user selects back on the brightness page and returns to the main page
    Then the status bar on the main page of the lamp app offers the way home
    And the main page of the lamp app has no button that leads back

The User Returns Home From The Second Page Of An App
    # The stories cannot touch the display. The test suite "status_bar" checks that a touch
    # on the status bar triggers this action.
    Given the user is in the launcher
    And the status bar of the launcher offers no way home
    When the user opens the lamp app from the launcher
    And the user opens the brightness page from the main page of the lamp app
    And the user goes home with the status bar of the brightness page
    Then the user is in the launcher

*** Keywords ***
The user is in the launcher
    Page Should Be    launcher/main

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

The user goes home with the status bar of the ${page} page
    Page Should Be    lamp/${page}
    Screen Should Show    id:status-home
    Trigger Action    home
    Page Should Be    launcher/main

The status bar on the ${page} page of the lamp app offers the way home
    Page Should Be    lamp/${page}
    Screen Should Show    id:status-home

The status bar of the launcher offers no way home
    Page Should Be    launcher/main
    Screen Should Not Show    id:status-home

The ${page} page of the lamp app has no button that leads back
    Page Should Be    lamp/${page}
    Screen Should Not Show    id:back
