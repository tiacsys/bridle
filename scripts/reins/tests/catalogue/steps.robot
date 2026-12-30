# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    Steps for the test of the listener. The library here takes the place of a device.
Library          ReinsLibrary    codes=${CODES}    broken=${BROKEN}

*** Variables ***
${CODES}         en,de
${BROKEN}        ${EMPTY}

*** Test Cases ***
The Cook Stops Baking
    Open Page    bake/main
    The cook waits for 20 ms
    The cook stops baking

*** Keywords ***
The cook waits for ${duration} ms
    Sleep    ${duration} ms

The cook stops baking
    Choose    Stop
    Choose    Yes
