# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    The keywords have to notice when something is wrong, and say what the user sees.
Resource         ${BUILD_DIR}/reins.resource
Library          OperatingSystem
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Variables ***
${SHOWS}    Page trouble/main shows: text "Only a text" [note], button "Twin"

*** Test Cases ***
A Page That Does Not Open Leaves The User On The Main Page
    Given the user is on the main page of the trouble app
    When the user selects the broken page on the main page
    Then the user is still on the main page of the trouble app
    And the user can still select the working page on the main page

A Wrong Expectation Tells What Is On The Screen
    Fails With    The screen does not show "Nonsense". ${SHOWS}
    ...    Screen Should Show    Nonsense
    Fails With    The screen shows "Twin". ${SHOWS}
    ...    Screen Should Not Show    Twin
    Fails With    The page is not "trouble/other". ${SHOWS}
    ...    Page Should Be    trouble/other
    Fails With    "id:note" does not show "Nonsense". ${SHOWS}
    ...    Element Should Show    id:note    Nonsense
    Fails With    "id:other" does not show "Nonsense". ${SHOWS}
    ...    Element Should Show    id:other    Nonsense
    Fails With    "Twin" is there more than once. ${SHOWS}
    ...    Element Should Show    Twin    Twin
    Fails With    The page is not "trouble/other". ${SHOWS}
    ...    Go Back To    trouble/other

Something That Cannot Be Chosen
    Fails With    The user cannot choose "Nonsense". ${SHOWS}
    ...    Choose    Nonsense
    Fails With    The user cannot choose "Only a text". ${SHOWS}
    ...    Choose    Only a text
    Fails With    The user cannot choose "id:note". ${SHOWS}
    ...    Choose    id:note
    Fails With    "Twin" is there more than once. ${SHOWS}
    ...    Choose    Twin

A Value
    Set Value    id:level    7
    Element Should Show    id:level    7
    Set Value    id:level    3
    Element Should Show    id:level    3
    Set Value    id:level    3
    Element Should Show    id:level    3

A Value That Cannot Be Reached
    Fails With    "id:level" stops at 10. ${SHOWS}
    ...    Set Value    id:level    11
    Fails With    The focus cannot move, a value is being edited. ${SHOWS}
    ...    Choose    id:open-other

A Value That Is Skipped
    Fails With    "id:coarse" jumps from 5 to 10. ${SHOWS}
    ...    Set Value    id:coarse    7

An Element Without A Value
    Fails With    The user cannot edit "id:harmless". ${SHOWS}
    ...    Set Value    id:harmless    1

A Text That Changes
    Choose    id:count
    ${screens} =    Watch Screen Until Element Shows    id:counter    3    within=10s
    Should Be True    len($screens) >= 3
    Fails With    "id:counter" does not show "3".
    ...    Element Should Keep Showing    id:counter    3    for=5s
    Element Should Show    id:counter    done    within=10s
    Element Should Keep Showing    id:counter    done    for=500ms
    Fails With    "id:counter" does not show "3".
    ...    Watch Screen Until Element Shows    id:counter    3    within=200ms

A Page Or An Action That Does Not Exist
    Fails With    Page does not exist: trouble/nowhere
    ...    Open Page    trouble/nowhere
    Fails With    Action does not exist: dance
    ...    Trigger Action    dance

An Error That No Step Deals With
    Choose    id:open-broken
    Fails With    The device logged an error: reins: Page trouble/broken does not open
    ...    Stop Device

An Error That Is Not In The Log
    Fails With    No error with "Nothing like this" in the log. Other errors: none
    ...    Error Should Be Logged    Nothing like this
    Choose    id:open-broken
    Fails With    No error with "Nothing like this" in the log. Other errors: reins: Page
    ...    Error Should Be Logged    Nothing like this
    Error Should Be Logged    Page trouble/broken does not open
    Fails With    No error with "Page trouble/broken does not open" in the log.
    ...    Error Should Be Logged    Page trouble/broken does not open

The Device Stops By Itself
    Fails With    The device has stopped, its last output was:
    ...    Choose    id:stop
    Fails With    The device is not running
    ...    Get Screen

An Old Line Is Not The Answer
    Get Screen
    Fails With    No sign of the answer to "help"
    ...    Send Command    help    ^@reins .*$    timeout=1

A Text That Does Not Fit Is A Warning
    Open Page    trouble/tight
    ${findings}=    Get File    ${OUTPUT_DIR}/fit.jsonl
    Should Contain X Times    ${findings}    "id": "tight"    1
    Should Contain    ${findings}    "story": "${TEST_NAME}", "page": "trouble/tight", "language": "en"
    Should Contain    ${findings}    "problem": "cut", "text": "Too long for 40 pixels"
    # The same finding is only written once.
    Check That Texts Fit
    ${again}=    Get File    ${OUTPUT_DIR}/fit.jsonl
    Should Be Equal    ${again}    ${findings}

A Text That Does Not Fit Fails The Story If The Product Wants This
    VAR    ${FIT_CHECK}    fail    scope=TEST
    Open Page    trouble/other
    Fails With    Page trouble/tight, language en, 320x240: the text "Too long for 40 pixels" [tight] is cut
    ...    Look At The Tight Page
    VAR    ${FIT_CHECK}    off    scope=TEST
    ${findings}=    Check That Texts Fit
    Should Be Empty    ${findings}
    VAR    ${FIT_CHECK}    sometimes    scope=TEST
    Fails With    ValueError: \${FIT_CHECK} is "sometimes"
    ...    Check That Texts Fit

A Text That Only Fits In The Language Of The Story
    VAR    ${FIT_LANGUAGES}    all    scope=TEST
    Open Page    trouble/bread
    ${findings}=    Get File    ${OUTPUT_DIR}/fit.jsonl
    Should Contain X Times    ${findings}    "id": "bread"    1
    Should Contain    ${findings}    "page": "trouble/bread", "language": "de"
    Should Contain    ${findings}    "problem": "cut", "text": "Roggenvollkornbrot"
    # The user sees the old language again.
    Element Should Show    id:bread    Rye bread
    ${answer}=    Send Command    reins language    ^@reins .*$
    Should Contain    ${answer}    "language":"en"

*** Keywords ***
Look At The Tight Page
    Open Page    trouble/tight
    Check That Texts Fit

Fails With
    [Arguments]    ${message}    ${keyword}    @{arguments}    &{options}
    Run Keyword And Expect Error    STARTS: ${message}    ${keyword}    @{arguments}    &{options}

The user is ${still:(still )?}on the main page of the trouble app
    Page Should Be    trouble/main

The user selects the broken page on the main page
    Page Should Be    trouble/main
    Choose    id:open-broken
    Error Should Be Logged    Page trouble/broken does not open

The user can still select the working page on the main page
    Page Should Be    trouble/main
    Choose    id:open-other
    Page Should Be    trouble/other
