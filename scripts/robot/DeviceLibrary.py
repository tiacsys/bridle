# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Robot Framework library that runs a Zephyr application in the simulator.

It starts the application, sends shell commands and reads their answers. It knows
nothing about the application, other libraries build their keywords on it.
"""

import os
import re
import subprocess
import threading
import time

from robot.api import logger
from robot.api.deco import keyword, library

PROMPT = 'uart:~$ '
ANSI = re.compile(r'\x1b\[[0-9;?]*[a-zA-Z]')
ERROR = re.compile(r'<err> (.*)')


@library(scope='GLOBAL')
class DeviceLibrary:
    """Keywords to start and stop the simulator, and to send shell commands.

    A story fails if the application logs an error that no step has dealt with.
    """

    def __init__(self, binary, directory='.', timeout=30):
        """Files that the application writes end up in ``directory``."""
        self._binary = str(binary)
        self._directory = str(directory)
        self._timeout = float(timeout)
        self._changed = threading.Condition()
        self._process = None
        self._reset()

    def _reset(self):
        self._output = ''
        self._ended = False
        # Everything before these positions has been used already.
        self._read_position = 0
        self._error_position = 0
        self._errors = []

    @keyword
    def start_device(self):
        """Start the application from the beginning, and wait until its shell is ready."""
        if self._process is not None:
            raise AssertionError('The device is already running')

        # Without a window, unless the person who runs the story asks for one.
        env = {'SDL_VIDEODRIVER': 'dummy', **os.environ}
        self._reset()
        # The process lives longer than this function, stop_device() ends it.
        # pylint: disable-next=consider-using-with
        self._process = subprocess.Popen(
            [self._binary],
            cwd=self._directory,
            env=env,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            bufsize=0,
        )
        threading.Thread(target=self._read_output, args=(self._process,), daemon=True).start()
        try:
            self._wait_for(re.compile(re.escape(PROMPT)), 'the shell')
        except AssertionError:
            self._kill()
            raise

    @keyword
    def stop_device(self):
        """Stop the application, and check that no logged error is left.

        This belongs in the teardown of every story. It does nothing if the
        application is not running.
        """
        if self._process is None:
            return

        crashed = self._process.poll()
        self._kill()
        logger.info(f'Output of the device:\n{self._output}')
        if crashed is not None:
            raise AssertionError(f'The device has stopped by itself, exit code {crashed}')
        self._find_errors()
        if self._errors:
            raise AssertionError('The device logged an error: ' + ', '.join(self._errors))

    @keyword
    def error_should_be_logged(self, text):
        """Check that the device has logged an error with this text, and accept it.

        This removes one error. All others still make the story fail at its end.
        """
        self._find_errors()
        for error in self._errors:
            if text in error:
                self._errors.remove(error)
                return
        logged = ', '.join(self._errors) or 'none'
        raise AssertionError(f'No error with "{text}" in the log. Other errors: {logged}')

    @keyword
    def send_command(self, command, answer, timeout=None):
        """Send a shell command, and return the first line that matches ``answer``.

        ``answer`` is a regular expression. Only the output after the command counts,
        so an earlier line can never be the answer.
        """
        if self._process is None:
            raise AssertionError('The device is not running, use "Start Device" first')

        with self._changed:
            self._read_position = len(self._output)
            begin = self._read_position
        try:
            self._process.stdin.write(f'{command}\n'.encode())
        except OSError as error:
            raise AssertionError(f'The device has stopped:\n{self._output[-2000:]}') from error

        try:
            match = self._wait_for(
                re.compile(answer, re.MULTILINE), f'the answer to "{command}"', timeout
            )
        except AssertionError:
            # A late answer must not be taken for the one to the next command.
            self._kill()
            raise
        finally:
            logger.info(self._output[begin : self._read_position])
        self._find_errors()

        return match.group(0)

    def _find_errors(self):
        with self._changed:
            # The last line may not be complete yet.
            end = self._output.rfind('\n') + 1
            new = self._output[self._error_position : end]
            self._error_position = max(end, self._error_position)

        for message in ERROR.findall(new):
            self._errors.append(message)
            # The story goes on, so the report has to show where it happened.
            logger.warn(f'The device logged an error: {message}')

    def _kill(self):
        process, self._process = self._process, None
        process.kill()
        process.wait()
        with self._changed:
            self._changed.wait_for(lambda: self._ended, 5)
        process.stdin.close()

    def _read_output(self, process):
        pending = b''
        while data := process.stdout.read(4096):
            pending += data
            # Keep an unfinished escape sequence or character for the next round.
            end = len(pending)
            escape = pending.rfind(b'\x1b')
            if escape >= 0 and not re.match(rb'\x1b\[[0-9;?]*[a-zA-Z]', pending[escape:]):
                end = escape
            try:
                text = pending[:end].decode()
            except UnicodeDecodeError as error:
                if error.end == end and end - error.start < 4:
                    end = error.start
                text = pending[:end].decode(errors='replace')
            pending = pending[end:]
            with self._changed:
                self._output += ANSI.sub('', text).replace('\r', '')
                self._changed.notify_all()
        process.stdout.close()
        with self._changed:
            self._ended = True
            self._changed.notify_all()

    def _wait_for(self, pattern, what, timeout=None):
        timeout = self._timeout if timeout is None else float(timeout)
        end = time.monotonic() + timeout
        with self._changed:
            while True:
                match = pattern.search(self._output, self._read_position)
                if match:
                    self._read_position = match.end()
                    return match
                if self._ended:
                    reason = 'The device has stopped'
                elif time.monotonic() >= end:
                    reason = f'No sign of {what} after {timeout:g} s'
                else:
                    self._changed.wait(end - time.monotonic())
                    continue
                raise AssertionError(f'{reason}, its last output was:\n{self._output[-2000:]}')
