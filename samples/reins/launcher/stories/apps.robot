# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

*** Settings ***
Documentation    What a user does with the apps of a device that has keys.
Resource         ${BUILD_DIR}/reins.resource
Test Setup       Start Device
Test Teardown    Stop Device
Test Timeout     2 minutes

*** Test Cases ***
The User Opens An App From The Launcher And Returns Home
    Given the launcher shows the apps Lamp and About
    When the user opens the Lamp app from the launcher
    And the user opens the color page from the main page of the lamp app
    And the user goes home from the color page of the lamp app to the launcher
    Then the launcher shows the apps Lamp and About

The User Switches The Lamp On
    Given the user is on the main page of the lamp app
    And the power on the main page of the lamp app is Off
    When the user selects the power on the main page of the lamp app
    Then the power on the main page of the lamp app is On

The Status Bar Tells On Every Page That The Lamp Is On
    Given the user is on the main page of the lamp app
    And the status bar does not tell that the lamp is on
    When the user selects the power on the main page of the lamp app
    And the user goes home from the main page of the lamp app to the launcher
    Then the status bar tells that the lamp is on

The Status Bar Tells Where The User Is
    Given the launcher shows the apps Lamp and About
    And the title in the status bar is Apps
    When the user opens the Lamp app from the launcher
    And the user opens the brightness page from the main page of the lamp app
    Then the title in the status bar is Brightness

The Color From The Color Page Appears On The Main Page
    Given the user is on the main page of the lamp app
    And the color on the main page of the lamp app is White
    When the user opens the color page from the main page of the lamp app
    And the user selects blue on the color page of the lamp app
    Then the color on the main page of the lamp app is Blue

The Brightness From The Brightness Page Appears On The Main Page
    Given the user is on the main page of the lamp app
    And the brightness on the main page of the lamp app is 100 %
    When the user opens the brightness page from the main page of the lamp app
    And the user lowers the brightness on the brightness page from 100 % to 70 %
    And the user goes back from the brightness page to the main page of the lamp app
    Then the brightness on the main page of the lamp app is 70 %

A Device With A Key For Back Needs No Button For It
    Given the user is on the main page of the lamp app
    When the user opens the color page from the main page of the lamp app
    Then the color page of the lamp app has no button that leads back

The User Changes The Language While A Page Is Open
    Given the user is on the main page of the lamp app
    When the user changes the language to German
    Then the main page of the lamp app is in German
    When the user opens the color page from the main page of the lamp app
    And the user changes the language to English
    Then the color page of the lamp app is in English

All Buttons And Long Texts Follow The Language
    Given the user is on the brightness page of the lamp app
    When the user changes the language to German
    Then the buttons of the brightness page are in German
    And the pages of the about app follow the language

*** Keywords ***
The launcher shows the apps ${first} and ${second}
    Page Should Be    launcher/main
    Screen Should Show    ${first}
    Screen Should Show    ${second}

The user opens the ${title} app from the launcher
    Page Should Be    launcher/main
    Choose    ${title}

The user is on the ${page} page of the lamp app
    Open Page    lamp/${page}

The user opens the ${page} page from the main page of the lamp app
    Page Should Be    lamp/main
    Choose    id:${page}
    Page Should Be    lamp/${page}

The user goes home from the ${page} page of the lamp app to the launcher
    Page Should Be    lamp/${page}
    Trigger Action    home
    Page Should Be    launcher/main

The user goes back from the ${page} page to the main page of the lamp app
    Page Should Be    lamp/${page}
    Go Back To    lamp/main

The user selects the power on the main page of the lamp app
    Page Should Be    lamp/main
    Choose    id:power

The user selects ${color} on the color page of the lamp app
    Page Should Be    lamp/color
    Choose    id:${color}

The user lowers the brightness on the brightness page from ${old} % to ${new} %
    Page Should Be    lamp/brightness
    Element Should Show    id:brightness    ${old} %
    ${steps} =    Evaluate    (${old} - ${new}) // 10
    Repeat Keyword    ${steps} times    Choose    id:darker
    Element Should Show    id:brightness    ${new} %

The ${setting} on the main page of the lamp app is ${value}
    Page Should Be    lamp/main
    Element Should Show    id:${setting}    ${value}

The ${page} page of the lamp app has no button that leads back
    Page Should Be    lamp/${page}
    Screen Should Not Show    id:back

The user changes the language to German
    Change Language    de

The user changes the language to English
    Change Language    en

The main page of the lamp app is in German
    Page Should Be    lamp/main
    Element Should Show    id:power    Licht
    Element Should Show    id:power    Aus
    Element Should Show    id:brightness    Helligkeit
    Element Should Show    id:color    Farbe
    Element Should Show    id:color    Weiß

The color page of the lamp app is in English
    Page Should Be    lamp/color
    Element Should Show    id:white    White
    Element Should Show    id:white    Current
    Element Should Show    id:yellow    Yellow

The buttons of the brightness page are in German
    Page Should Be    lamp/brightness
    Element Should Show    id:darker    Dunkler
    Element Should Show    id:lighter    Heller

The pages of the about app follow the language
    Open Page    about/main
    Element Should Show    id:open-license    Lizenz
    Change Language    en
    Element Should Show    id:open-license    License
    Open Page    about/license
    Change Language    de
    Element Should Show    id:license
    ...    Der Code dieses Beispiels steht unter der Apache-Lizenz, Version 2.0.

The title in the status bar is ${title}
    Element Should Show    id:status-title    ${title}

The status bar tells that the lamp is on
    Element Should Show    id:status-lamp    Lamp on

The status bar does not tell that the lamp is on
    Screen Should Not Show    id:status-lamp
