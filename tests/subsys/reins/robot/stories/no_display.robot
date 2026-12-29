# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    A backend does not have to know whether a text fits. The other keywords still work.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The Stories Work Without The Check
    Page Should Be    trouble/main
    Open Page    trouble/other
    Page Should Be    trouble/other

Only The Keyword For The Check Fails
    Run Keyword And Expect Error    *The backend cannot check this
    ...    Check That Texts Fit
    Page Should Be    trouble/main
