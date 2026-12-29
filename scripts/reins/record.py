#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Record the animated pictures of the documentation.

The script builds the gallery twice, without and with effects, and runs it in the simulator.
It operates the gallery with the shell commands of Reins, and "reins capture" saves one
screenshot after the other. Each picture is an animated WebP file.

The device gets all commands at its start, and its clock does not depend on that of the PC. So
two runs create the same files, no matter how fast the PC is.

Without arguments, it creates all pictures again:

  bridle/scripts/reins/record.py
"""

import argparse
import io
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import NamedTuple

from PIL import Image

BRIDLE = Path(__file__).resolve().parents[2]
GALLERY = BRIDLE / 'samples/reins/gallery'
PICTURES = BRIDLE / 'doc/bridle/reins/img'
BOARD = 'native_sim/native/64'

# LVGL draws every 33 ms.
INTERVAL_MS = 33
MAX_BYTES = 200 * 1024
# For one recording, in seconds of the PC
TIMEOUT = 60
# How long the device runs in addition to the recording, in seconds of the device
SPARE_TIME = 10
PREFIX = '@reins '
MISSING = 'A screenshot of the series is missing'


class RecordError(Exception):
    """Something that the user has to know."""


class Recording(NamedTuple):
    """One picture."""

    effects: bool
    seconds: float
    # Commands before the picture starts
    before: tuple
    # Commands that the picture shows
    during: tuple


# The first action only shows the focus.
RECORDINGS = {
    'rolling-text': Recording(
        effects=True,
        seconds=4,
        before=('reins open gallery/effects', 'reins action next'),
        during=('reins action next',),
    ),
    'gliding-bar': Recording(
        effects=True,
        seconds=3,
        before=('reins open gallery/bar', 'reins action next', 'reins action next'),
        during=(
            'kernel sleep 400',
            'reins action select',
            'kernel sleep 900',
            'reins action previous',
            'reins action select',
        ),
    ),
    'dialog-plain': Recording(
        effects=False,
        seconds=3,
        before=('reins open gallery/dialogs', 'reins action next'),
        during=(
            'kernel sleep 600',
            'reins action select',
            'kernel sleep 1600',
            'reins action back',
        ),
    ),
    'dialog-effects': Recording(
        effects=True,
        seconds=3,
        before=('reins open gallery/dialogs', 'reins action next'),
        during=(
            'kernel sleep 600',
            'reins action select',
            'kernel sleep 1600',
            'reins action back',
        ),
    ),
    'page-slide': Recording(
        effects=False,
        seconds=3,
        before=('reins open gallery/main', 'reins action next'),
        during=(
            'kernel sleep 500',
            'reins action select',
            'kernel sleep 1000',
            'reins action back',
        ),
    ),
}


def last_lines(output):
    return ''.join(f'\n  {line}' for line in output.splitlines()[-10:])


def run_device(program, commands, seconds, folder):
    """Run the commands on a simulated device, and check the answers."""
    script = folder / 'commands'
    script.write_text(''.join(f'{command}\n' for command in commands))
    try:
        with script.open() as stdin:
            result = subprocess.run(
                [str(program), '-no-rt', f'-stop_at={seconds}'],
                cwd=folder,
                env={**os.environ, 'SDL_VIDEODRIVER': 'dummy'},
                stdin=stdin,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
                errors='replace',
                timeout=TIMEOUT,
                check=False,
            )
    except subprocess.TimeoutExpired as error:
        output = (error.stdout or b'').decode(errors='replace')
        raise RecordError(
            f'{program} has not stopped after {TIMEOUT} seconds{last_lines(output)}'
        ) from error

    if MISSING in result.stdout:
        raise RecordError(f'{MISSING}{last_lines(result.stdout)}')
    answers = [
        json.loads(line.partition(PREFIX)[2])
        for line in result.stdout.splitlines()
        if PREFIX in line
    ]
    questions = [command for command in commands if command.startswith('reins ')]
    for command, answer in zip(questions, answers, strict=False):
        if not answer['ok']:
            raise RecordError(f'{command}: {answer["error"]}')
    if len(answers) < len(questions):
        raise RecordError(f'{questions[len(answers)]}: no answer{last_lines(result.stdout)}')


def take_frames(program, recording, folder):
    """Let the device save its screenshots, and return their paths."""
    count = round(recording.seconds * 1000 / INTERVAL_MS)
    files = [folder / f'f-{number:03}.ppm' for number in range(count)]
    commands = [
        *recording.before,
        f'reins capture f {count} {INTERVAL_MS}',
        *recording.during,
    ]
    run_device(program, commands, recording.seconds + SPARE_TIME, folder)
    missing = [file.name for file in files if not file.exists()]
    if missing:
        raise RecordError(f'{missing[0]} is missing, the device had too little time')

    return files


def make_picture(files):
    """Return the frames as an animation that repeats."""
    frames = [Image.open(file) for file in files]
    data = io.BytesIO()
    frames[0].save(
        data,
        format='WEBP',
        save_all=True,
        append_images=frames[1:],
        duration=INTERVAL_MS,
        loop=0,
        lossless=True,
        method=6,
    )

    return data.getvalue()


def record(name, program, out_dir):
    """Create one picture."""
    path = out_dir / f'{name}.webp'
    with tempfile.TemporaryDirectory() as folder:
        files = take_frames(program, RECORDINGS[name], Path(folder))
        picture = make_picture(files)
    if len(picture) > MAX_BYTES:
        raise RecordError(
            f'{path} would have {len(picture)} bytes, at most {MAX_BYTES} are allowed'
        )
    path.write_bytes(picture)
    print(f'{path}: {len(files)} frames, {len(picture)} bytes')


def build(effects, build_dir):
    """Build the gallery for a display of 240 x 240 pixels, and return the program."""
    print(f'Building the gallery {"with" if effects else "without"} effects', flush=True)
    command = ['west', 'build', '--pristine', 'always', '--no-sysbuild', '--board', BOARD]
    command += ['--snippet', 'reins-shell', '--build-dir', str(build_dir), str(GALLERY), '--']
    command += ['-DEXTRA_DTC_OVERLAY_FILE=touch_only.overlay']
    command += ['-DCONFIG_LV_COLOR_FORMAT_RGB565=y']
    command += ['-DCONFIG_SDL_DISPLAY_USE_HARDWARE_ACCELERATOR=n']
    # Several commands arrive at once.
    command += ['-DCONFIG_SHELL_BACKEND_SERIAL_RX_RING_BUFFER_SIZE=1024']
    if effects:
        command += ['-DEXTRA_CONF_FILE=effects.conf']
    try:
        result = subprocess.run(
            command,
            cwd=BRIDLE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            check=False,
        )
    except FileNotFoundError as error:
        raise RecordError('west is missing, activate the environment of Zephyr first') from error
    if result.returncode != 0:
        print(result.stdout, file=sys.stderr)
        raise RecordError('The gallery does not build')

    return build_dir / 'zephyr/zephyr.exe'


def parse_args(argv):
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
        allow_abbrev=False,
    )
    parser.add_argument(
        '--build-dir',
        type=Path,
        help='keep the two builds in this folder (default: a temporary one)',
    )
    parser.add_argument(
        '--out', type=Path, default=PICTURES, help='folder for the pictures (default: %(default)s)'
    )

    return parser.parse_args(argv)


def record_all(build_dir, out_dir):
    programs = {
        effects: build(effects, build_dir / name)
        for effects, name in ((False, 'plain'), (True, 'effects'))
    }
    out_dir.mkdir(parents=True, exist_ok=True)
    for name, recording in RECORDINGS.items():
        record(name, programs[recording.effects], out_dir)


def main(argv=None):
    args = parse_args(argv)
    try:
        if args.build_dir is not None:
            record_all(args.build_dir.resolve(), args.out)
        else:
            with tempfile.TemporaryDirectory() as folder:
                record_all(Path(folder), args.out)
    except RecordError as error:
        print(f'Error: {error}', file=sys.stderr)
        return 1

    return 0


if __name__ == '__main__':
    sys.exit(main())
