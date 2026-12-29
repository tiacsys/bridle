# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a developer sees in the gallery on a device that has keys.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Developer Sees All Elements Of Reins
    Given the developer is on the start page of the gallery
    When the developer opens the colors page from the start page
    Then the colors page shows the color BACKGROUND
    When the developer goes back and opens the fonts page
    Then the fonts page shows the text size LARGE
    When the developer goes back and opens the spaces page
    Then the spaces page shows the space NORMAL with 8 px
    When the developer goes back and opens the widgets page
    Then the widgets page shows a slider and a button that are disabled
    When the developer goes back and opens the buckles page
    Then the buckles page shows a row that is pressed
    When the developer goes back and opens the list page
    Then the list page shows a row with the value On
    When the developer goes back and opens the content page
    Then the content page shows a slider at 50
    When the developer goes back and opens the plain page
    Then the plain page shows a text
    When the developer goes back and opens the effects page
    Then the effects page shows that no effect is on

The Developer Reaches The End Of A Long Page With Keys
    Given the developer is on the buckles page of the gallery
    And the buckles page does not show the disabled button of a bar
    When the developer moves the focus back to the last part of the buckles page
    Then the buckles page shows the disabled button of a bar

The Developer Changes A Value With Keys
    Given the developer is on the content page of the gallery
    When the developer raises the slider on the content page to 52
    And the developer selects More on the content page
    Then the content page shows a slider at 62

The Developer Answers Each Kind Of Dialog With Keys
    Given the developer is on the dialogs page of the gallery
    When the developer opens the message and selects OK
    Then the dialogs page shows the answer OK
    When the developer opens the confirm and selects Yes
    Then the dialogs page shows the answer Yes
    When the developer opens the choice and selects Pizza
    Then the dialogs page shows the answer Pizza
    When the developer opens the confirm and goes back
    Then the dialogs page shows the answer Cancelled

*** Keywords ***
The developer opens the ${kind} and selects ${answer}
    Page Should Be    gallery/dialogs
    Choose    id:${kind}
    Dialog Should Be Open    ${kind}
    Choose    ${answer}
    No Dialog Should Be Open

The developer opens the ${kind} and goes back
    Page Should Be    gallery/dialogs
    Choose    id:${kind}
    Dialog Should Be Open    ${kind}
    Trigger Action    back
    No Dialog Should Be Open
    Page Should Be    gallery/dialogs

The dialogs page shows the answer ${answer}
    Page Should Be    gallery/dialogs
    Element Should Show    id:answer    ${answer}

The developer is on the start page of the gallery
    Page Should Be    gallery/main

The developer is on the ${page} page of the gallery
    Open Page    gallery/${page}

The developer opens the ${page} page from the start page
    Page Should Be    gallery/main
    Choose    id:${page}
    Page Should Be    gallery/${page}

The developer goes back and opens the ${page} page
    Go Back To    gallery/main
    Choose    id:${page}
    Page Should Be    gallery/${page}

The colors page shows the color ${name}
    Page Should Be    gallery/colors
    Element Should Show    id:${name}    ${name}

The fonts page shows the text size ${name}
    Page Should Be    gallery/fonts
    Element Should Show    id:${name}    ${name}

The spaces page shows the space ${name} with ${size}
    Page Should Be    gallery/spaces
    Element Should Show    id:${name}    ${size}

The widgets page shows a slider and a button that are disabled
    Page Should Be    gallery/widgets
    Screen Should Show    id:slider-disabled
    Screen Should Show    id:button-disabled

The buckles page shows a row that is pressed
    Page Should Be    gallery/buckles
    Screen Should Show    id:row-pressed

The buckles page does not show the disabled button of a bar
    Page Should Be    gallery/buckles
    Screen Should Not Show    id:bar-disabled

The developer moves the focus back to the last part of the buckles page
    # The first action only shows the focus. The second one wraps around to the last part.
    Page Should Be    gallery/buckles
    Trigger Action    previous
    Trigger Action    previous

The buckles page shows the disabled button of a bar
    Page Should Be    gallery/buckles
    Screen Should Show    id:bar-disabled

The list page shows a row with the value ${value}
    Page Should Be    gallery/list
    Element Should Show    id:row-value    ${value}

The content page shows a slider at ${value}
    Page Should Be    gallery/content
    Element Should Show    id:slider    ${value}

The developer raises the slider on the content page to ${value}
    Page Should Be    gallery/content
    Set Value    id:slider    ${value}

The developer selects ${button} on the content page
    Page Should Be    gallery/content
    Choose    ${button}

The effects page shows that no effect is on
    Page Should Be    gallery/effects
    # The row of the bar is further down.
    FOR    ${effect}    IN    roll    translucent    shadow    blur
        Element Should Show    id:${effect}    Off
    END

The plain page shows a text
    Page Should Be    gallery/plain
    Screen Should Show    id:plain-text
