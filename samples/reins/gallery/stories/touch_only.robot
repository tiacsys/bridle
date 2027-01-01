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

The Developer Answers Each Kind Of Dialog Without Keys
    # The test suite "lvgl" touches the buttons of a dialog.
    Given the developer came to the dialogs page from the main page
    When the developer opens the message and selects OK
    Then the dialogs page shows the answer OK
    When the developer opens the confirm and selects No
    Then the dialogs page shows the answer No
    When the developer opens the choice and selects Cake
    Then the dialogs page shows the answer Cake
    # Without a key for back, a choice has an answer that cancels.
    When the developer opens the choice and selects Cancel
    Then the dialogs page shows the answer Cancelled

The Developer Leaves A Dialog With The Status Bar
    Given the developer came to the dialogs page from the main page
    When the developer opens the confirm on the dialogs page
    And the developer goes home with the status bar of the dialogs page
    Then the developer is on the start page of the gallery

*** Keywords ***
The developer opens the ${kind} and selects ${answer}
    Page Should Be    gallery/dialogs
    Choose    id:${kind}
    Dialog Should Be Open    ${kind}
    Choose    ${answer}
    No Dialog Should Be Open

The developer opens the ${kind} on the dialogs page
    Page Should Be    gallery/dialogs
    Choose    id:${kind}
    Dialog Should Be Open    ${kind}

The developer goes home with the status bar of the ${page} page
    Page Should Be    gallery/${page}
    Trigger Action    home
    No Dialog Should Be Open

The dialogs page shows the answer ${answer}
    Page Should Be    gallery/dialogs
    Element Should Show    id:answer    ${answer}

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
