# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    With CONFIG_REINS_SHELL_TIME, only commands let the time of the device go on.
Library          OperatingSystem
Library          Process
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Variables ***
# What the device has told
${NOW}    ${None}

*** Test Cases ***
The Time Of The Device Stops Between Two Commands
    Given the device waits for 100 ms
    When the tester does nothing for 2 seconds
    And the device waits for 100 ms
    Then less than 200 ms have passed on the device

The Same Commands Always Meet The Device At The Same Time
    Given the device waits for 100 ms
    When the tester does nothing for 1 second
    And the tester starts the device again
    And the device waits for 100 ms
    Then the device has the same time as before

A Series Of Screenshots Only Goes On With The Time
    Given the tester has started a series of 3 screenshots, one each 200 ms
    When the tester does nothing for 1 second
    Then the series has 1 screenshot
    When the device waits for 600 ms
    Then the series has 3 screenshots

The Time Also Stops After A Check That Is Not Possible
    [Tags]    no_display
    Given the device waits for 100 ms
    When the tester looks for texts that do not fit
    And the tester does nothing for 2 seconds
    And the device waits for 100 ms
    Then less than 1000 ms have passed on the device

The Simulator Ends When Nobody Can Send A Command Any More
    When the tester starts the simulator without any input
    Then the simulator ends by itself

*** Keywords ***
The device waits for ${duration} ms
    ${answer} =    Send Command    reins wait ${duration}    "time":[0-9]+,"stops":true
    ${told} =    Evaluate    int($answer.split(':')[1].split(',')[0])
    Set Test Variable    ${BEFORE}    ${NOW}
    Set Test Variable    ${NOW}    ${told}

The tester looks for texts that do not fit
    Send Command    reins fit    "ok":(true|false)

The tester does nothing for ${duration}
    Sleep    ${duration}

The tester starts the device again
    Stop Device
    Start Device

Less than ${duration} ms have passed on the device
    Should Be True    100 <= $NOW - $BEFORE < ${duration}

The tester has started a series of ${count} screenshots, one each ${interval} ms
    Remove Files    ${OUTPUT_DIR}/series-*.ppm
    Send Command    reins capture series ${count} ${interval}    "ok":true

The series has ${count} screenshot${s}
    ${files} =    Count Files In Directory    ${OUTPUT_DIR}    series-*.ppm
    Should Be Equal As Integers    ${files}    ${count}

The tester starts the simulator without any input
    # An endless simulator gets a signal after the timeout, so its exit code is not 0.
    ${result} =    Run Process    ${BUILD_DIR}/zephyr/zephyr.exe    stdin=/dev/null    timeout=10s
    Set Test Variable    ${RESULT}    ${result}

The simulator ends by itself
    Should Be Equal As Integers    ${RESULT.rc}    0

The device has the same time as before
    Should Be Equal    ${NOW}    ${BEFORE}
