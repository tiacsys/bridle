# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a developer sees in the gallery if the theme has effects.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Developer Sees Which Effects Are On
    Given the developer is on the effects page of the gallery
    Then the effects page shows that shadow is On
    And the effects page shows that blur is On
    And the effects page shows the whole long text

The Developer Opens A Dialog With Effects
    Given the developer is on the effects page of the gallery
    When the developer opens the dialog of shadow and closes it
    Then the developer is still on the effects page

The Developer Changes A Bar That Glides
    Given the developer is on the bar page of the gallery
    When the developer selects More on the bar page
    Then the bar page shows a bar at 80

*** Keywords ***
The developer is on the ${page} page of the gallery
    Open Page    gallery/${page}

The developer is still on the effects page
    Page Should Be    gallery/effects

The effects page shows that ${effect} is ${state}
    Page Should Be    gallery/effects
    Element Should Show    id:${effect}    ${state}

The effects page shows the whole long text
    # It is too long for the row. The user sees it in parts, the story gets all of it.
    Element Should Show    id:roll    Long texts move to their end and back

The developer opens the dialog of ${effect} and closes it
    Page Should Be    gallery/effects
    Choose    id:${effect}
    Dialog Should Be Open    message
    Choose    OK
    No Dialog Should Be Open

The developer selects ${button} on the bar page
    Page Should Be    gallery/bar
    Choose    ${button}

The bar page shows a bar at ${value}
    Page Should Be    gallery/bar
    Element Should Show    id:bar    ${value}
