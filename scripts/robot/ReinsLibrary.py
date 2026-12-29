# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Robot Framework library that operates the GUI of a Reins application.

It uses the shell commands of Reins. Every keyword returns when its effect is visible,
so a story never needs to wait for that.

An element is given by its text, or by its id with "id:" in front.
"""

import json
import time

from robot.api import logger
from robot.api.deco import keyword, library
from robot.libraries.BuiltIn import BuiltIn
from robot.utils import timestr_to_secs

# More steps than this mean that the focus does not come around.
MAX_FOCUS_STEPS = 200

# How long to wait between two looks at the screen, in seconds
LOOK_INTERVAL = 0.05


@library(scope='GLOBAL')
class ReinsLibrary:
    """Keywords to select, read and input something."""

    # Select

    @keyword
    def choose(self, element):
        """Move the focus to an element, and select it."""
        self._focus(element)
        self.trigger_action('select')

    @keyword
    def go_back_to(self, page):
        """Go back, and check that this leads to the page, for example ``bake/main``."""
        self.trigger_action('back')
        self.page_should_be(page)

    @keyword
    def open_page(self, page):
        """Go directly to a page, for example ``bake/time``."""
        self._command(f'open {page}')

    @keyword
    def change_language(self, code):
        """Change the language of the device, for example to ``de``."""
        self._command(f'language {code}')

    # Read

    @keyword
    def page_should_be(self, page):
        """Check which page is visible, for example ``bake/time``."""
        screen = self.get_screen()
        if screen['page'] != page:
            raise AssertionError(f'The page is not "{page}". {describe(screen)}')

    @keyword
    def element_should_show(self, element, text, within=0):
        """Check what an element shows.

        This is its text, or its value if it has no text. An element with two texts, such as
        a list row with a title and a value, shows both of them. With ``within``, for example
        ``within=20s``, the element may need some time for that.
        """
        end = time.monotonic() + timestr_to_secs(within)
        while True:
            screen = self.get_screen()
            if shows(screen, element, text):
                return
            if time.monotonic() >= end:
                raise AssertionError(f'"{element}" does not show "{text}". {describe(screen)}')
            time.sleep(LOOK_INTERVAL)

    @keyword
    def element_should_keep_showing(self, element, text, **time_span):
        """Check that an element shows the same all the time, for example with ``for=3s``."""
        if set(time_span) != {'for'}:
            raise ValueError('This keyword needs a time, for example "for=3s"')

        end = time.monotonic() + timestr_to_secs(time_span['for'])
        while True:
            self.element_should_show(element, text)
            if time.monotonic() >= end:
                return
            time.sleep(LOOK_INTERVAL)

    @keyword
    def watch_screen_until_element_shows(self, element, text, within):
        """Return all the different screens until an element shows this text.

        Each one is the same as from ``Get Screen``.
        """
        end = time.monotonic() + timestr_to_secs(within)
        screens = []
        while True:
            screen = self.get_screen()
            if not screens or screens[-1] != screen:
                screens.append(screen)
            if shows(screen, element, text):
                return screens
            if time.monotonic() >= end:
                raise AssertionError(f'"{element}" does not show "{text}". {describe(screen)}')
            time.sleep(LOOK_INTERVAL)

    @keyword
    def screen_should_show(self, text):
        """Check that the user sees an element with exactly this text."""
        screen = self.get_screen()
        if not find(screen, text):
            raise AssertionError(f'The screen does not show "{text}". {describe(screen)}')

    @keyword
    def screen_should_not_show(self, text):
        """Check that the user does not see an element with exactly this text."""
        screen = self.get_screen()
        if find(screen, text):
            raise AssertionError(f'The screen shows "{text}". {describe(screen)}')

    @keyword
    def dialog_should_be_open(self, kind, of='page', within=0):
        """Check that the user sees a dialog of a kind, of a page or of the system.

        The kind is ``message``, ``confirm`` or ``choice``, and ``of`` is ``page`` or
        ``system``. Then the other keywords only see the elements of the dialog. With
        ``within``, for example ``within=20s``, the dialog may need some time to open.
        """
        if of not in ('page', 'system'):
            raise ValueError(f'"{of}" is neither "page" nor "system"')

        end = time.monotonic() + timestr_to_secs(within)
        while True:
            screen = self.get_screen()
            if screen.get('dialog') == {'kind': kind, 'system': of == 'system'}:
                return
            if time.monotonic() >= end:
                raise AssertionError(f'There is no {kind} dialog of the {of}. {describe(screen)}')
            time.sleep(LOOK_INTERVAL)

    @keyword
    def no_dialog_should_be_open(self):
        """Check that the user does not see a dialog."""
        screen = self.get_screen()
        if 'dialog' in screen:
            raise AssertionError(f'A dialog is open. {describe(screen)}')

    # Input

    @keyword
    def set_value(self, element, number):
        """Change the value of an element step by step, with the same actions as a user."""
        wanted = int(number)
        self._focus(element)
        self.trigger_action('select')

        while True:
            screen, found = self._get_element(element)
            if not found.get('editing'):
                raise AssertionError(f'The user cannot edit "{element}". {describe(screen)}')
            if 'value' not in found:
                raise AssertionError(f'"{element}" has no value. {describe(screen)}')
            value = found['value']
            if value == wanted:
                break
            self.trigger_action('right' if value < wanted else 'left')
            screen, found = self._get_element(element)
            if found['value'] == value:
                raise AssertionError(f'"{element}" stops at {value}. {describe(screen)}')
            if (found['value'] < wanted) != (value < wanted) and found['value'] != wanted:
                raise AssertionError(
                    f'"{element}" jumps from {value} to {found["value"]}. {describe(screen)}'
                )

        self.trigger_action('select')

    # Building blocks for other keywords

    @keyword
    def trigger_action(self, name):
        """Trigger any action by its name, also one that the product defines."""
        self._command(f'action {name}')

    @keyword
    def get_screen(self):
        """Return the answer of ``reins screen``."""
        screen = self._command('screen')
        logger.info(describe(screen))
        return screen

    def _get_element(self, element):
        screen = self.get_screen()
        return screen, only(screen, element, usable=True)

    def _focus(self, element):
        first = None
        moved = False
        for _ in range(MAX_FOCUS_STEPS):
            screen = self.get_screen()
            elements = screen['elements']
            # A title can have the same text as a button, but only one of them is usable.
            found = only(screen, element, usable=True, missing_ok=True)
            if found and found.get('focused'):
                return
            if any(e.get('editing') for e in elements):
                raise AssertionError(
                    f'The focus cannot move, a value is being edited. {describe(screen)}'
                )
            if first is None and any(e.get('focused') for e in elements):
                first = elements
            elif elements != first:
                moved = True
            elif moved:
                # Back at the beginning
                break
            self.trigger_action('next')

        raise AssertionError(f'The user cannot choose "{element}". {describe(screen)}')

    def _command(self, command):
        device = BuiltIn().get_library_instance('DeviceLibrary')
        line = device.send_command(f'reins {command}', r'^@reins .*$(?=\n)')
        try:
            answer = json.loads(line.removeprefix('@reins '))
        except ValueError as error:
            raise AssertionError(f'The answer is damaged: {line}') from error

        if not answer['ok']:
            raise AssertionError(f'{answer["error"]}: {answer["name"]}')
        if not answer['settled']:
            raise AssertionError(f'The screen does not come to rest after "reins {command}"')

        return answer


def find(screen, element):
    """Return all visible elements with this text or id."""
    if element.startswith('id:'):
        return [e for e in screen['elements'] if e.get('id') == element[3:]]
    return [e for e in screen['elements'] if element in (e.get('text'), e.get('detail'))]


def only(screen, element, usable=False, missing_ok=False):
    """Return the one visible element with this text or id."""
    found = [e for e in find(screen, element) if e.get('usable') or not usable]
    if not found:
        if missing_ok:
            return None
        raise AssertionError(f'"{element}" is not visible. {describe(screen)}')
    if len(found) > 1:
        raise AssertionError(f'"{element}" is there more than once. {describe(screen)}')
    return found[0]


def shows(screen, element, text):
    """Tell whether an element shows this text or value. It may not be visible yet."""
    found = only(screen, element, missing_ok=True)
    if found is None:
        return False
    return str(text) in (str(found.get('text', found.get('value'))), found.get('detail'))


def describe(screen):
    """Describe the screen in one line, for the report."""
    parts = []
    for element in screen['elements']:
        part = element['kind']
        if 'text' in element:
            part += f' "{element["text"]}"'
        if 'detail' in element:
            part += f' "{element["detail"]}"'
        if 'value' in element:
            part += f' = {element["value"]}'
        if 'id' in element:
            part += f' [{element["id"]}]'
        if element.get('focused'):
            part += ' (focused)'
        parts.append(part)
    dialog = ' below a dialog, which' if 'dialog' in screen else ''
    return f'Page {screen["page"]}{dialog} shows: ' + (', '.join(parts) or 'nothing')
