# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Listener of Robot Framework that takes a picture after each step of a story.

The stories stay as they are: scripts/reins/catalogue.py passes this file to Robot
Framework. After each step, and when a dialog opens inside of a step, it shows the same
screen in all languages of the image. Then it goes on in the language of the story.

The pictures must be the same in each run, although a temperature changes by itself. So
the image needs CONFIG_REINS_SHELL_TIME, and a story that sleeps lets the time of the
device go on.

The results are in the output folder of Robot Framework: the pictures, and STEPS with one
line of JSON for each story, step and image.
"""

import json
from pathlib import Path

from robot.libraries.BuiltIn import BuiltIn
from robot.utils import timestr_to_secs

STEPS = 'steps.jsonl'

# How often to look whether a dialog is back, and how long to wait each time, in ms
DIALOG_LOOKS = 40
DIALOG_WAIT = 25


def dialog_of(screen):
    """Return what makes a dialog different from the one before, or None without a dialog."""
    if not screen.get('dialog'):
        return None
    return screen['dialog'], [element.get('text') for element in screen['elements']]


def sentence_of(data):
    """Return a step as it is in the story."""
    return ' '.join([data.name, *map(str, data.args)])


class CatalogueListener:
    """Writes down what the user sees after each step."""

    ROBOT_LISTENER_API_VERSION = 3

    def __init__(self):
        self._folder = None
        self._reins = None
        self._story = None
        self._pictures = 0
        self._languages = None
        self._step = None
        # The dialog of the last picture, with its texts
        self._dialog = None

    def start_test(self, data, _):
        """A story begins."""
        builtin = BuiltIn()
        if self._folder is None:
            self._folder = Path(builtin.get_variable_value('${OUTPUT_DIR}'))
            (self._folder / STEPS).write_text('', encoding='utf-8')
        self._story = data.name
        self._dialog = None
        self._write(
            {
                'kind': 'story',
                'story': data.name,
                'suite': data.parent.name,
                'about': data.parent.doc,
            }
        )
        self._try(self._use_library)

    def _use_library(self):
        self._reins = BuiltIn().get_library_instance('ReinsLibrary')

    def end_test(self, _, result):
        """A story ends."""
        self._write(
            {
                'kind': 'end',
                'story': self._story,
                'passed': result.passed,
                'message': result.message,
            }
        )
        self._story = None

    def start_library_keyword(self, data, implementation, result):
        """A story that sleeps wants the device to go on."""
        # Robot Framework does not call the general method if there is a special one.
        self.start_keyword(data, result)
        if self._story and implementation.full_name == 'BuiltIn.Sleep':
            self._try(lambda: self._sleep(result.args[0]))

    def _sleep(self, duration):
        # The argument is as in the story, for example ${duration}.
        seconds = timestr_to_secs(BuiltIn().replace_variables(duration))
        self._reins.ask(f'wait {round(seconds * 1000)}')

    def start_keyword(self, data, result):
        """A step begins, or a keyword inside of one."""
        if self._is_step(data) and result.type == 'KEYWORD':
            self._step = sentence_of(data)

    def end_keyword(self, data, result):
        """A step ends, or a keyword inside of one."""
        if not self._is_step(data):
            return
        if result.type == 'KEYWORD' and result.passed:
            self._try(lambda: self._take_pictures(sentence_of(data)))
        self._step = None

    def end_library_keyword(self, data, implementation, result):
        """A step can open a dialog and close it again, so look also inside of the step."""
        if self._is_step(data):
            if implementation.full_name == 'DeviceLibrary.Stop Device':
                # There is nothing to see any more.
                self._step = None
            else:
                self.end_keyword(data, result)
        elif self._step and result.passed and implementation.owner.name == 'ReinsLibrary':
            self._try(self._take_new_dialog)

    def _is_step(self, data):
        return self._story and data.parent.__class__.__name__ == 'TestCase'

    def _take_new_dialog(self):
        dialog = dialog_of(self._reins.ask('screen'))
        if dialog and dialog != self._dialog:
            self._take_pictures(self._step, inside=True)
        self._dialog = dialog

    def _take_pictures(self, step, inside=False):
        dialog = self._reins.ask('screen').get('dialog')
        if self._languages is None:
            self._ask_image(dialog)
        screens = {}

        def look(code):
            screen = self._screen_with(dialog)
            self._pictures += 1
            picture = f'{self._pictures:04}-{code}.ppm'
            self._reins.ask(f'capture {picture}')
            screens[code] = {
                'picture': picture,
                'page': screen['page'],
                'dialog': screen.get('dialog'),
                'elements': screen['elements'],
            }

        # A story can change the language.
        current = self._reins.ask('texts')['language']
        self._in_each_language(self._languages, current, dialog, look)
        self._dialog = dialog_of(screens[current])
        self._write(
            {
                'kind': 'step',
                'story': self._story,
                'step': step,
                'inside': inside,
                'screens': screens,
            }
        )

    def _ask_image(self, dialog):
        if not self._reins.ask('wait 0')['stops']:
            raise AssertionError('The image needs CONFIG_REINS_SHELL_TIME=y')
        answer = self._reins.ask('texts')
        names = {language['code']: language['name'] for language in answer['languages']}
        texts = {}
        untranslated = {}

        def look(code):
            answers = self._reins.ask('texts')['texts']
            # A text with a number has several forms.
            texts[code] = {text['id']: text.get('forms') or [text['text']] for text in answers}
            untranslated[code] = [t['id'] for t in answers if not t.get('translated', True)]

        self._in_each_language(list(names), answer['language'], dialog, look)
        self._write(
            {
                'kind': 'image',
                'languages': names,
                'texts': texts,
                'untranslated': untranslated,
            }
        )
        self._languages = list(names)

    def _in_each_language(self, languages, current, dialog, look):
        """Call a function in each language. The one of the story comes first and comes back."""
        look(current)
        others = [code for code in languages if code != current]
        # An image with one fixed language does not have the command.
        if not others:
            return

        def go_back():
            self._reins.ask('preview')
            self._screen_with(dialog)

        try:
            for code in others:
                self._reins.ask(f'preview {code}')
                look(code)
        except Exception:
            # This error is the one that helps. An error on the way back is only written down.
            self._try(go_back)
            raise
        go_back()

    def _screen_with(self, dialog):
        """Return the screen as soon as the same dialog is open.

        A dialog with a number in its text closes and opens again for another language.
        """
        for _ in range(DIALOG_LOOKS):
            screen = self._reins.ask('screen')
            if screen.get('dialog') == dialog:
                return screen
            self._reins.ask(f'wait {DIALOG_WAIT}')
        raise AssertionError('The dialog does not come back in another language')

    def _try(self, action):
        """Robot Framework only logs an exception of a listener, so write it down as well."""
        try:
            action()
        except Exception as error:  # pylint: disable=broad-exception-caught
            self._write({'kind': 'error', 'story': self._story, 'message': str(error)})

    def _write(self, record):
        with (self._folder / STEPS).open('a', encoding='utf-8') as file:
            file.write(json.dumps(record, ensure_ascii=False) + '\n')
