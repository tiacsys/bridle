# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests of the library for stories, with a simulated device and a simulated clock.

Run them with: python3 -m pytest scripts/reins/tests
"""

import json
import sys
from pathlib import Path

import pytest

pytest.importorskip('robot')

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'robot'))

import ReinsLibrary as reins  # noqa: E402

LANGUAGES = [{'code': 'de', 'name': 'Deutsch'}, {'code': 'en', 'name': 'English'}]


class Device:
    """Answers the shell commands, and is also the clock."""

    def __init__(self):
        self.time = 0
        # How long one answer takes, in seconds
        self.duration = {'fit': 0, 'preview': 0}
        self.commands = []
        # Commands that never come to rest
        self.broken = set()
        self.can_check = True
        # With CONFIG_REINS_SHELL_TIME, the device has its own clock, and "sleep" does not move it.
        self.stops = False
        self.own_time = 0
        # The dialog that is open, at any time
        self.dialog = lambda: None
        self.language = 'en'
        self.findings = []
        # The text on the display, at any time
        self.text = lambda: 'Bread'

    def send_command(self, command, _answer):
        command = command.removeprefix('reins ')
        self.commands.append(command)
        name, _, argument = command.partition(' ')
        self.time += self.duration.get(name, 0)
        answer = {'ok': True, 'page': 'shop/main', 'settled': command not in self.broken}
        if name == 'screen':
            answer['elements'] = [{'kind': 'text', 'id': 'note', 'text': self.text()}]
        elif name == 'wait':
            self.own_time += int(argument)
            answer |= {'time': self.own_time, 'stops': self.stops}
        elif name == 'preview':
            self.language = argument or 'en'
        elif name == 'fit' and self.can_check:
            answer |= {'language': self.language, 'languages': LANGUAGES}
            answer['findings'] = self.findings
        elif name == 'fit':
            answer = {'ok': False, 'supported': False, 'error': 'Cannot check', 'name': 'fit'}
        if name in ('screen', 'fit') and self.dialog():
            answer['dialog'] = self.dialog()
        return '@reins ' + json.dumps(answer)

    def sleep(self, seconds):
        self.time += seconds


@pytest.fixture
def device(monkeypatch):
    device = Device()
    monkeypatch.setattr(reins.time, 'monotonic', lambda: device.time)
    monkeypatch.setattr(reins.time, 'sleep', device.sleep)
    return device


@pytest.fixture
def variables(monkeypatch, tmp_path, device):
    """Variables of the story"""
    values = {'${FIT_LANGUAGES}': 'all', '${OUTPUT_DIR}': str(tmp_path)}

    class BuiltIn:
        def get_library_instance(self, _name):
            return device

        def get_variable_value(self, name, default=None):
            return values.get(name, default)

    monkeypatch.setattr(reins, 'BuiltIn', BuiltIn)
    return values


@pytest.fixture
def library(variables):
    return reins.ReinsLibrary()


@pytest.fixture
def warnings(monkeypatch):
    messages = []
    monkeypatch.setattr(reins.logger, 'warn', messages.append)
    return messages


def test_slow_check_does_not_use_up_the_time(library, device):
    # Each check takes much longer than the story wants to wait.
    device.duration = {'fit': 10, 'preview': 10}
    start = device.time
    looks = []

    def text():
        looks.append(device.time)
        # The text is always new, so there is a check each time.
        return 'x' * len(looks) if len(looks) < 8 else 'Done'

    device.text = text
    library.element_should_show('id:note', 'Done', within='1s')
    assert device.time - start > 10


def test_time_without_a_check_counts(library, device, variables):
    variables['${FIT_CHECK}'] = 'off'
    with pytest.raises(AssertionError, match='does not show "Done"'):
        library.element_should_show('id:note', 'Done', within='1s')
    assert 1 <= device.time < 1.2


def test_language_comes_back_after_an_error(library, device, warnings):
    device.broken = {'preview de'}
    with pytest.raises(AssertionError, match='after "reins preview de"'):
        library.get_screen()
    assert device.commands[-1] == 'preview'
    assert device.language == 'en'
    assert not warnings


def test_first_error_is_reported(library, device, warnings):
    device.broken = {'preview de', 'preview'}
    with pytest.raises(AssertionError, match='after "reins preview de"'):
        library.get_screen()
    assert device.commands[-1] == 'preview'
    assert len(warnings) == 1
    assert 'after "reins preview"' in warnings[0]


def test_device_that_cannot_check(library, device):
    device.can_check = False
    library.get_screen()
    device.text = lambda: 'Butter'
    library.get_screen()
    # It is only asked once.
    assert [c for c in device.commands if c != 'wait 0'] == ['screen', 'fit', 'screen']

    with pytest.raises(AssertionError, match='Cannot check'):
        library.check_that_texts_fit()


def wait_until_shown(library):
    library.element_should_show('id:note', 'Hot')


def watch(library):
    screens = library.watch_screen_until_element_shows('id:note', 'Hot', within='0s')
    assert [s['elements'][0]['text'] for s in screens] == ['Hot']


@pytest.mark.parametrize('keyword', [wait_until_shown, watch])
def test_text_that_is_gone_after_the_check(library, device, keyword):
    device.text = lambda: 'Hot' if 'fit' not in device.commands else 'Cold'
    keyword(library)
    assert 'fit' in device.commands


def test_screen_after_the_check(library, device):
    device.text = lambda: 'Hot' if 'fit' not in device.commands else 'Cold'
    assert library.get_screen()['elements'][0]['text'] == 'Cold'


def test_other_options_check_again(library, device, variables, warnings):
    def checks():
        device.commands.clear()
        library.get_screen()
        return device.commands.count('fit')

    device.findings = [{'problem': 'cut', 'text': 'Bread', 'id': 'note'}]
    variables['${FIT_LANGUAGES}'] = 'current'
    variables['${FIT_CHECK}'] = 'off'
    assert checks() == 0
    # It was not checked before, so it is still new.
    variables['${FIT_CHECK}'] = 'warn'
    assert checks() == 1
    assert checks() == 0
    assert len(warnings) == 1
    variables['${FIT_LANGUAGES}'] = 'all'
    assert checks() > 1
    # A warning in one story does not hide the error in the next one.
    variables['${FIT_CHECK}'] = 'fail'
    with pytest.raises(AssertionError, match='"Bread" \\[note\\] is cut'):
        library.get_screen()


def test_number_with_more_digits_is_new(library, device):
    for text, is_new in (('9 °C', True), ('8 °C', False), ('100 °C', True)):
        device.commands.clear()
        device.text = lambda text=text: text
        library.get_screen()
        assert ('fit' in device.commands) == is_new


def test_question_about_the_time_comes_once(library, device):
    library.element_should_keep_showing('id:note', 'Bread', **{'for': '1s'})
    assert device.commands.count('wait 0') == 1


def test_time_of_the_device(library, device):
    # The device only gets warm while it runs, however long the PC waits.
    device.stops = True
    device.text = lambda: 'Hot' if device.own_time >= 900 else 'Cold'
    library.element_should_show('id:note', 'Hot', within='1s')
    assert device.time == 0

    device.text = lambda: 'Cold'
    begin = device.own_time
    with pytest.raises(AssertionError, match='does not show "Hot"'):
        library.element_should_show('id:note', 'Hot', within='1s')
    assert 1000 <= device.own_time - begin < 1200


@pytest.mark.parametrize('comes_back', [True, False])
def test_dialog_of_a_device_whose_time_stops(library, device, comes_back):
    # In another language, the dialog closes and opens again after 500 ms, or never.
    device.stops = True
    changed = {'at': 0, 'language': 'en'}

    def dialog():
        if device.language != changed['language']:
            changed.update(at=device.own_time, language=device.language)
        is_back = comes_back and device.own_time - changed['at'] >= 500
        return {'kind': 'message'} if changed['at'] == 0 or is_back else None

    device.dialog = dialog
    device.own_time = 1000
    library.get_screen()
    # Two changes: to German and back
    assert device.own_time - 1000 == pytest.approx(1000 if comes_back else 4000, abs=100)
    assert device.time == 0
