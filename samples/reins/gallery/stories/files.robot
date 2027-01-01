# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a developer sees in the gallery if the pictures come from files.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Developer Looks At Two Pages With Their Own Pictures
    Given the developer is on the morning page of the gallery
    When the developer opens the evening page from there
    Then the evening page shows its text
    And the developer goes back to the morning page

*** Keywords ***
The developer is on the ${page} page of the gallery
    Open Page    gallery/${page}

The developer opens the evening page from there
    Page Should Be    gallery/morning
    Choose    id:evening

The evening page shows its text
    Page Should Be    gallery/evening
    Screen Should Show    This page has a picture of its own.

The developer goes back to the morning page
    Trigger Action    back
    Page Should Be    gallery/morning
