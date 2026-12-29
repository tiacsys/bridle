# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a cook does with the oven.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Oven Heats Up To The Target Temperature And Holds It
    Given the cook is on the main page of the oven
    And the target temperature is 180 °C
    When the cook lowers the target temperature from 180 °C to 100 °C
    Then the oven heats up to 100 °C
    And the oven holds 100 °C

The Baking Time From The Timer Page Appears On The Main Page
    Given the cook is on the timer page of the oven
    And the baking time on the timer page is 30 min
    When the cook sets the baking time on the timer page to 45 min
    And the cook goes back to the main page
    Then the baking time on the main page is 45 min

The Cook Can Follow The Oven Temperature Up To The Target Temperature
    Given the cook is on the main page of the oven
    And the target temperature is 180 °C
    And the oven temperature is below 180 °C
    When the cook watches the oven heat up to 180 °C
    Then the cook has seen the oven temperature rise in small steps
    And the cook has seen at a glance how hot the oven is

The Cook Stops Baking Only After A Question
    Given the cook has started to bake
    When the cook wants to stop baking and decides to go on
    Then the oven still bakes
    When the cook wants to stop baking and confirms it
    Then the oven does not bake any more

A Cook Changes To German In The Middle Of Setting The Timer
    Given the cook is on the timer page of the oven
    And the cook sets the baking time on the timer page to 45 min
    When the cook changes the language to German
    Then the timer page speaks German and is still half set
    When the cook starts to bake in German
    Then the main page tells in German how long the oven bakes

A Question Changes To German And The Cook Can Still Answer It
    Given the cook has started to bake
    And the cook wants to stop baking
    When the cook changes the language to German
    Then the question is in German
    When the cook answers the question in German with yes
    Then the oven does not bake any more

*** Keywords ***
The cook is on the ${page} page of the oven
    Open Page    oven/${page}

The target temperature is ${temperature}
    Page Should Be    oven/main
    Element Should Show    id:target    Target ${temperature}

The cook lowers the target temperature from ${old} °C to ${new} °C
    The target temperature is ${old} °C
    ${steps} =    Evaluate    (${old} - ${new}) // 10
    Repeat Keyword    ${steps} times    Choose    id:colder
    The target temperature is ${new} °C

The oven heats up to ${temperature}
    # The simulated heater needs 8 seconds for this.
    Element Should Show    id:temperature    ${temperature}    within=20s

The oven holds ${temperature}
    # An oven that ignores the target is 10 °C hotter after one second.
    Element Should Keep Showing    id:temperature    ${temperature}    for=3s

The baking time on the ${page} page is ${time}
    Page Should Be    oven/${page}
    Element Should Show    id:baking-time    ${time}

The cook sets the baking time on the timer page to ${minutes} min
    Page Should Be    oven/timer
    Set Value    id:baking-time-control    ${minutes}

The cook goes back to the main page
    Go Back To    oven/main

The oven temperature is below ${limit} °C
    ${screen} =    Get Screen
    ${screens} =    Create List    ${screen}
    ${temperatures} =    Temperatures On    ${screens}
    Should Be True    ${temperatures}[0] < ${limit}

The cook watches the oven heat up to ${temperature}
    # The simulated heater needs 16 seconds from 20 °C to 180 °C.
    ${screens} =    Watch Screen Until Element Shows    id:temperature    ${temperature}
    ...    within=40s
    Set Test Variable    ${SEEN}    ${screens}

The cook has seen the oven temperature rise in small steps
    # The heater changes by 2 °C at a time. Larger steps mean that the display lags behind.
    ${temperatures} =    Temperatures On    ${SEEN}
    ${steps} =    Evaluate    [b - a for a, b in zip($temperatures, $temperatures[1:])]
    Should Be True    len($steps) > 10 and all(0 < step <= 10 for step in $steps)
    ...    The cook saw these temperatures: ${temperatures}

The cook has seen at a glance how hot the oven is
    # This is the bar. It has to show the same as the number.
    ${temperatures} =    Temperatures On    ${SEEN}
    ${bar} =    Values Of    temperature-bar    value    ${SEEN}
    Should Be Equal    ${bar}    ${temperatures}

Temperatures On
    [Arguments]    ${screens}
    ${texts} =    Values Of    temperature    text    ${screens}
    ${temperatures} =    Evaluate    [int(text.split()[0]) for text in $texts]
    RETURN    ${temperatures}

Values Of
    [Documentation]    What one element has shown on each of the screens
    [Arguments]    ${id}    ${key}    ${screens}
    ${values} =    Evaluate
    ...    [e[$key] for s in $screens for e in s['elements'] if e.get('id') == $id]
    RETURN    ${values}

The cook has started to bake
    Open Page    oven/timer
    Choose    id:start
    Page Should Be    oven/main
    Element Should Show    id:baking-time    30 min left

The cook wants to stop baking and ${decision}
    Open Page    oven/timer
    Choose    id:start
    Dialog Should Be Open    confirm
    IF    $decision == 'decides to go on'
        Choose    Go on
    ELSE
        Choose    Stop
    END
    No Dialog Should Be Open
    Go Back To    oven/main

The oven still bakes
    Element Should Show    id:baking-time    30 min left

The oven does not bake any more
    Element Should Show    id:baking-time    30 min

The cook changes the language to German
    Change Language    de

The timer page speaks German and is still half set
    Page Should Be    oven/timer
    Screen Should Show    Zurück
    Element Should Show    id:baking-time    45 min
    Element Should Show    id:baking-time-control    45
    ${screen} =    Get Screen
    ${focused} =    Evaluate    [e.get('id') for e in $screen['elements'] if e.get('focused')]
    Should Be Equal    ${focused}[0]    baking-time-control

The cook starts to bake in German
    Choose    id:start

The main page tells in German how long the oven bakes
    Page Should Be    oven/main
    Element Should Show    id:status-title    Ofen
    Element Should Show    id:target    Ziel 180 °C
    Element Should Show    id:baking-time    Noch 45 min

The cook wants to stop baking
    Open Page    oven/timer
    Choose    id:start
    Dialog Should Be Open    confirm

The question is in German
    Dialog Should Be Open    confirm
    Screen Should Show    Backen beenden?
    Screen Should Show    Die restliche Zeit geht verloren.
    Screen Should Show    Nein

The cook answers the question in German with yes
    Choose    Ja
    No Dialog Should Be Open
    Go Back To    oven/main
