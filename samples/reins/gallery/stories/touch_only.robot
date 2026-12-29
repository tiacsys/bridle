# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a developer sees in the gallery on a device that has nothing but a touch panel.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Developer Opens Each Page And Goes Home With The Status Bar
    # The stories cannot touch the display. The test suite "status_bar" checks that a touch
    # on the status bar triggers this action.
    Given the developer is on the start page of the gallery
    When the developer opens the colors page and goes home with its status bar
    And the developer opens the fonts page and goes home with its status bar
    And the developer opens the spaces page and goes home with its status bar
    And the developer opens the widgets page and goes home with its status bar
    And the developer opens the buckles page and goes home with its status bar
    And the developer opens the list page and goes home with its status bar
    And the developer opens the content page and goes home with its status bar
    And the developer opens the plain page and goes home with its status bar
    Then the developer is on the start page of the gallery

The Fixed States Do Not Stop The Developer
    Given the developer came to the widgets page from the colors page
    When the developer selects back on the widgets page
    Then the developer is on the colors page of the gallery

*** Keywords ***
The developer is on the start page of the gallery
    Page Should Be    gallery/main

The developer opens the ${page} page and goes home with its status bar
    Page Should Be    gallery/main
    Choose    id:${page}
    Page Should Be    gallery/${page}
    Screen Should Show    id:status-home
    Trigger Action    home
    Page Should Be    gallery/main

The developer came to the ${page} page from the ${first} page
    Open Page    gallery/${first}
    Open Page    gallery/${page}

The developer selects back on the ${page} page
    Page Should Be    gallery/${page}
    Choose    id:back

The developer is on the ${page} page of the gallery
    Page Should Be    gallery/${page}
