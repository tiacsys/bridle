# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Takes the place of the real library and of a device, for the test of the listener."""

from pathlib import Path

from robot.api.deco import keyword, library
from robot.libraries.BuiltIn import BuiltIn


@library(scope='SUITE')
class ReinsLibrary:
    """A device with one page and one dialog."""

    def __init__(self, codes='en,de', broken=''):
        self._codes = codes
        self._broken = broken
        self._language = 'en'
        self._dialog = False
        # For how many looks the dialog is closed after a change of the language
        self._closed = 0

    @keyword
    def open_page(self, _page):
        """Do nothing, there is only one page."""

    @keyword
    def choose(self, element):
        """Open the dialog, or answer it."""
        self._dialog = element == 'Stop'
        self._closed = 0

    def ask(self, command):
        """Answer like the shell of a device."""
        output = Path(BuiltIn().get_variable_value('${OUTPUT_DIR}'))
        with (output / 'commands.txt').open('a', encoding='utf-8') as file:
            file.write(command + '\n')

        name, _, argument = command.partition(' ')
        if name == 'capture':
            (output / argument).write_bytes(b'P6\n1 1\n255\n' + bytes(3))
        elif name == 'preview':
            self._language = argument or 'en'
            self._closed = 2
            assert self._language != self._broken, 'The device does not answer'
        elif name == 'wait':
            return {'time': 0, 'stops': True}
        elif name == 'texts':
            texts = [{'id': 'bake_title', 'text': 'Bake'}, {'id': 'left', 'forms': ['1', '%d']}]
            if self._language != 'en':
                texts[0]['translated'] = False
            names = {'en': 'English', 'de': 'Deutsch', 'fr': 'Français'}
            codes = self._codes.split(',')
            languages = [{'code': code, 'name': names[code]} for code in codes]
            return {'language': self._language, 'languages': languages, 'texts': texts}
        elif name == 'screen':
            screen = {'page': 'bake/main', 'elements': [{'kind': 'text', 'text': 'Bake'}]}
            self._closed -= 1
            is_open = self._dialog and self._closed < 0
            return {**screen, 'dialog': {'kind': 'confirm'}} if is_open else screen
        return {}
