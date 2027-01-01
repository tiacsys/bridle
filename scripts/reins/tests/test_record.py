# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests of the script that records pictures. A small program takes the place of the device.

Run them with: python3 -m pytest scripts/reins/tests
"""

import sys
from pathlib import Path

import pytest
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import record  # noqa: E402

# It answers like the shell of Reins, and saves the whole series at once.
DEVICE = f"""\
#!{sys.executable}
import sys
import time

for line in sys.stdin:
    words = line.split()
    print('uart:~$ ' + line, end='')
    if words[0] != 'reins':
        continue
    if words[1] == 'crash':
        sys.exit(1)
    if words[1] == 'hang':
        sys.stdout.flush()
        time.sleep(30)
    if words[1] == 'lose':
        print('<err> reins: A screenshot of the series is missing (-5)')
    if words[1] == 'capture':
        for number in range(int(words[3])):
            with open(f'{{words[2]}}-{{number:03}}.ppm', 'wb') as file:
                file.write(b'P6\\n4 4\\n255\\n' + bytes([number * 9]) * 48)
    if words[1] == 'open' and words[2] == 'nowhere':
        print('@reins {{"ok":false,"error":"Page does not exist","name":"nowhere"}}', flush=True)
    else:
        print('@reins {{"ok":true,"page":"gallery/main","settled":true}}', flush=True)
"""


@pytest.fixture
def device(tmp_path):
    path = tmp_path / 'device.py'
    path.write_text(DEVICE)
    path.chmod(0o755)

    return path


def use(monkeypatch, before=(), during=()):
    recording = record.Recording(effects=False, seconds=0.5, before=before, during=during)
    monkeypatch.setattr(record, 'RECORDINGS', {'test': recording})


def test_picture(device, tmp_path, monkeypatch):
    use(monkeypatch, before=('reins open gallery',), during=('kernel sleep 9', 'reins action up'))
    record.record('test', device, tmp_path)

    with Image.open(tmp_path / 'test.webp') as picture:
        assert picture.size == (4, 4)
        assert picture.n_frames == 15
        # It repeats for ever.
        assert picture.info['loop'] == 0


def test_error_of_a_command(device, tmp_path, monkeypatch):
    use(monkeypatch, before=('reins open nowhere',))
    with pytest.raises(record.RecordError, match='reins open nowhere: Page does not exist'):
        record.record('test', device, tmp_path)


def test_device_stops(device, tmp_path, monkeypatch):
    use(monkeypatch, during=('reins crash',))
    with pytest.raises(record.RecordError, match='(?s)reins crash: no answer.*reins crash'):
        record.record('test', device, tmp_path)


def test_error_in_the_series(device, tmp_path, monkeypatch):
    use(monkeypatch, during=('reins lose',))
    with pytest.raises(record.RecordError, match='(?s)series is missing.*reins lose'):
        record.record('test', device, tmp_path)


def test_device_does_not_stop(device, tmp_path, monkeypatch):
    use(monkeypatch, during=('reins hang',))
    monkeypatch.setattr(record, 'TIMEOUT', 1)
    with pytest.raises(record.RecordError, match='(?s)not stopped after 1 seconds.*reins hang'):
        record.record('test', device, tmp_path)


def test_file_is_too_large(device, tmp_path, monkeypatch):
    use(monkeypatch)
    monkeypatch.setattr(record, 'MAX_BYTES', 10)
    (tmp_path / 'test.webp').write_text('old')
    with pytest.raises(record.RecordError, match='at most 10'):
        record.record('test', device, tmp_path)
    # The old file is still there.
    assert (tmp_path / 'test.webp').read_text() == 'old'


def test_west_is_missing(tmp_path, monkeypatch):
    monkeypatch.setenv('PATH', str(tmp_path))
    with pytest.raises(record.RecordError, match='west is missing'):
        record.build(False, tmp_path)


def test_recordings_are_short():
    for recording in record.RECORDINGS.values():
        assert 2 <= recording.seconds <= 4
