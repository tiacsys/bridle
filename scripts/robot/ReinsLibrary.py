# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Robot Framework library that operates the GUI of a Reins application.

It uses the shell commands of Reins. Every keyword returns when its effect is visible,
so a story never needs to wait for that.

An element is given by its text, or by its id with "id:" in front.

The library also looks for texts that the user cannot read completely, each time a story sees
something new. Two variables of the story change this:

* ``${FIT_CHECK}``: ``warn`` (default), ``fail`` or ``off``
* ``${FIT_LANGUAGES}``: ``current`` (default), or ``all`` to look at the page in each language
"""

import json
import os
import re
import time

from robot.api import logger
from robot.api.deco import keyword, library
from robot.libraries.BuiltIn import BuiltIn
from robot.utils import timestr_to_secs

# More steps than this mean that the focus does not come around.
MAX_FOCUS_STEPS = 200

# How long to wait between two looks at the screen, in seconds
LOOK_INTERVAL = 0.05

# How long a dialog may take to come back after a change of the language, in seconds
REOPEN_TIMEOUT = 2

# All findings of a run, one JSON object in each line, in the output folder of Robot Framework
FIT_FILE = 'fit.jsonl'


class NotSupportedError(AssertionError):
    """The device cannot look for texts that do not fit."""


@library(scope='GLOBAL')
class ReinsLibrary:
    """Keywords to select, read and input something."""

    def __init__(self):
        """Remember for the whole run what has been checked and found."""
        self._checked = set()
        self._found = set()
        self._written = False
        self._can_check = True
        # How long all checks have taken, which does not count for a story that waits
        self._check_time = 0
        # Whether the time of the device stops between two commands, unknown at first
        self._time_stops = None
        # How long this library has waited for such a device, in seconds
        self._waited = 0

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
        self.ask(f'open {page}')
        self.get_screen()

    @keyword
    def change_language(self, code):
        """Change the language of the device, for example to ``de``."""
        self.ask(f'language {code}')
        self.get_screen()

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
        end = self._now() + timestr_to_secs(within)
        while True:
            for screen in self._look():
                if shows(screen, element, text):
                    return
            if self._now() >= end:
                raise AssertionError(f'"{element}" does not show "{text}". {describe(screen)}')
            self._sleep(LOOK_INTERVAL)

    @keyword
    def element_should_keep_showing(self, element, text, **time_span):
        """Check that an element shows the same all the time, for example with ``for=3s``."""
        if set(time_span) != {'for'}:
            raise ValueError('This keyword needs a time, for example "for=3s"')

        end = self._now() + timestr_to_secs(time_span['for'])
        while True:
            self.element_should_show(element, text)
            if self._now() >= end:
                return
            self._sleep(LOOK_INTERVAL)

    @keyword
    def watch_screen_until_element_shows(self, element, text, within):
        """Return all the different screens until an element shows this text.

        Each one is the same as from ``Get Screen``.
        """
        end = self._now() + timestr_to_secs(within)
        screens = []
        while True:
            for screen in self._look():
                if not screens or screens[-1] != screen:
                    screens.append(screen)
                if shows(screen, element, text):
                    return screens
            if self._now() >= end:
                raise AssertionError(f'"{element}" does not show "{text}". {describe(screen)}')
            self._sleep(LOOK_INTERVAL)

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

        end = self._now() + timestr_to_secs(within)
        while True:
            for screen in self._look():
                if screen.get('dialog') == {'kind': kind, 'system': of == 'system'}:
                    return
            if self._now() >= end:
                raise AssertionError(f'There is no {kind} dialog of the {of}. {describe(screen)}')
            self._sleep(LOOK_INTERVAL)

    @keyword
    def no_dialog_should_be_open(self):
        """Check that the user does not see a dialog."""
        screen = self.get_screen()
        if 'dialog' in screen:
            raise AssertionError(f'A dialog is open. {describe(screen)}')

    @keyword
    def check_that_texts_fit(self):
        """Look for texts that are cut, shortened or covered, and return the findings.

        Other keywords do this on their own when they see something new. Use this one if only the
        size or the place of something has changed.
        """
        return self._check_fit()[0]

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
        self.ask(f'action {name}')

    @keyword
    def get_screen(self):
        """Return the answer of ``reins screen``."""
        return self._look()[-1]

    def _look(self):
        # Return the screen. If a check has shown other languages, return the screen after it, too.
        # A story that waits needs both, because what it waits for may be gone after the check.
        screens = [self._read_screen()]
        mode, languages = fit_options()
        # The same page can show other texts later, but a new number is nothing new.
        seen = (
            mode,
            languages,
            screens[0]['page'],
            str(screens[0].get('dialog')),
            tuple(
                without_numbers(e.get('text', '')) + '|' + without_numbers(e.get('detail', ''))
                for e in screens[0]['elements']
            ),
        )
        if self._can_check and mode != 'off' and seen not in self._checked:
            self._checked.add(seen)
            if self._check_new_screen():
                screens.append(self._read_screen())

        return screens

    def _read_screen(self):
        screen = self.ask('screen')
        logger.info(describe(screen))
        return screen

    def _sleep(self, seconds):
        """Wait. All pauses of this library go through here."""
        if self._does_time_stop():
            self.ask(f'wait {round(seconds * 1000)}')
            self._waited += seconds
        else:
            time.sleep(seconds)

    def _now(self):
        """Return a time in seconds that stands still during the checks."""
        return self._clock() - self._check_time

    def _clock(self):
        # If the time of the device stops, the time of the PC says nothing about the display. To ask
        # the device for its time costs some of it, so this only counts the pauses.
        return self._waited if self._does_time_stop() else time.monotonic()

    def _does_time_stop(self):
        # See CONFIG_REINS_SHELL_TIME.
        if self._time_stops is None:
            self._time_stops = self.ask('wait 0')['stops']
        return self._time_stops

    def _check_new_screen(self):
        # Return whether the check has changed the language for a moment.
        begin = self._clock()
        try:
            return self._check_fit()[1]
        except NotSupportedError as error:
            logger.info(f'The stories do not look for texts that do not fit: {error}')
            self._can_check = False
            return False
        finally:
            self._check_time += self._clock() - begin

    def _check_fit(self):
        mode, languages = fit_options()
        if mode == 'off':
            return [], False

        findings, switched = self._find_in_languages(languages)
        new = [f for f in findings if self._is_new(f)]
        self._write_findings(new)
        for finding in new:
            logger.warn(describe_finding(finding))
        if findings and mode == 'fail':
            raise AssertionError('; '.join(describe_finding(f) for f in findings))

        return findings, switched

    def _find_in_languages(self, languages):
        # Return the findings, and whether the device has shown other languages.
        answer = self._ask_fit()
        findings = with_place(answer)
        codes = [language['code'] for language in answer['languages']]
        others = [code for code in codes if code != answer['language']]
        if languages == 'current' or not others:
            return findings, False

        try:
            for code in others:
                self.ask(f'preview {code}')
                findings += with_place(self._fit_like(answer))
        except Exception:
            # The first error is the one that helps.
            try:
                self.ask('preview')
            except Exception as error:
                logger.warn(f'The language of the story does not come back: {error}')
            raise
        self.ask('preview')
        self._fit_like(answer)

        return findings, True

    def _fit_like(self, before):
        # A dialog with a formatted text has to close and open again for a new language.
        end = self._clock() + REOPEN_TIMEOUT
        while True:
            answer = self._ask_fit()
            if answer.get('dialog') == before.get('dialog') or self._clock() >= end:
                return answer
            self._sleep(LOOK_INTERVAL)

    def _ask_fit(self):
        answer = self._exchange('fit')
        if answer.get('supported') is False:
            raise NotSupportedError(answer['error'])
        return checked(answer, 'fit')

    def _is_new(self, finding):
        key = json.dumps({**finding, 'text': without_numbers(finding['text'])}, sort_keys=True)
        if key in self._found:
            return False
        self._found.add(key)
        return True

    def _write_findings(self, findings):
        built_in = BuiltIn()
        path = os.path.join(built_in.get_variable_value('${OUTPUT_DIR}'), FIT_FILE)
        story = built_in.get_variable_value('${TEST_NAME}')
        suite = built_in.get_variable_value('${SUITE_NAME}')
        # Also without a finding, so that an empty file means that everything fits.
        mode = 'a' if self._written else 'w'
        self._written = True
        with open(path, mode, encoding='utf-8') as file:
            for finding in findings:
                line = {'suite': suite, 'story': story, **finding}
                file.write(json.dumps(line, ensure_ascii=False) + '\n')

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

    def ask(self, command):
        """Send a command of ``reins``, and return its answer. For other libraries, no keyword."""
        return checked(self._exchange(command), command)

    def _exchange(self, command):
        device = BuiltIn().get_library_instance('DeviceLibrary')
        line = device.send_command(f'reins {command}', r'^@reins .*$(?=\n)')
        try:
            return json.loads(line.removeprefix('@reins '))
        except ValueError as error:
            raise AssertionError(f'The answer is damaged: {line}') from error


def checked(answer, command):
    """Return the answer if the command was possible and the screen is at rest."""
    if not answer['ok']:
        raise AssertionError(f'{answer["error"]}: {answer["name"]}')
    if not answer['settled']:
        raise AssertionError(f'The screen does not come to rest after "reins {command}"')

    return answer


def fit_options():
    """Return the values of FIT_CHECK and FIT_LANGUAGES."""
    return (
        variable('FIT_CHECK', 'warn', ('warn', 'fail', 'off')),
        variable('FIT_LANGUAGES', 'current', ('current', 'all')),
    )


def variable(name, default, allowed):
    """Return the value of a variable of the story, in lower case."""
    value = str(BuiltIn().get_variable_value(f'${{{name}}}', default)).lower()
    if value not in allowed:
        raise ValueError(f'${{{name}}} is "{value}", but has to be one of: {", ".join(allowed)}')
    return value


def without_numbers(text):
    """Return the text with the same sign for each digit, because values change all the time.

    The number of digits stays, because a longer number needs more space.
    """
    return re.sub(r'\d', '#', text)


def with_place(answer):
    """Return the findings of ``reins fit``, and add to each one where it is."""
    place = {key: answer[key] for key in ('page', 'language', 'width', 'height') if key in answer}
    if 'dialog' in answer:
        place['dialog'] = answer['dialog']
    return [{**place, **finding} for finding in answer['findings']]


def describe_finding(finding):
    """Describe a text that does not fit in one line, for the report."""
    place = f'Page {finding["page"]}'
    if 'dialog' in finding:
        place += f', {finding["dialog"]["kind"]} dialog'
    place += f', language {finding["language"]}'
    if 'width' in finding:
        place += f', {finding["width"]}x{finding["height"]}'
    name = f' [{finding["id"]}]' if 'id' in finding else ''
    return f'{place}: the text "{finding["text"]}"{name} is {finding["problem"]}'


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
