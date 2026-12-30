#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Check the recordings of the telemetry page in a headless Firefox.

The script generates runs with known contents. It checks how the page finds the runs in a
recording, what it saves, and the CSV file.
"""

import base64
import math
import struct
import sys
import tempfile
import time
from pathlib import Path

from bundle_page import bundle
from check_page import SECOND, Checks, cbor, channel, load
from firefox import Firefox

LENGTH_S = 12
# time in seconds after the start of the script, source, kind, value
EVENTS = [
    (1.0, 'script', 'print', 'fill'),
    (2.0, 'heater', 'state', 'heating'),
    (3.0, 'script', 'print', 'step'),
    (5.0, 'script', 'print', 'step'),
    (7.0, 'measure', 'fluid', True),
    (10.0, 'script', 'end', 'done'),
]


GROUPS = [
    ('slow', 'f32', SECOND, [channel('block', '°C'), channel('lid', '°C')]),
    ('fast', 'i32', SECOND // 2, [channel('position', 'steps')]),
]


def hello(now: int, states=(), device: str = 'check', groups=GROUPS) -> bytes:
    names = ('name', 'type', 'period', 'channels')
    content = {
        'version': 1,
        'device': device,
        'boot': 0x123456789ABC,
        # The page ignores a key of a later version.
        'later': [1, {'a': None}],
        'groups': [dict(zip(names, group, strict=True)) for group in groups],
        'states': list(states),
        'now': now,
    }
    return cbor([0, content])


def script_run(start: int, number: int, events=EVENTS, block: float = 20.0, position: int = 0):
    """Return the messages of a run of a script, without a hello."""
    messages = [
        (start, [2, start, 'script', 'run', number]),
        (start, [2, start, 'script', 'start', 'demo']),
    ]
    for second in range(LENGTH_S):
        at = start + second * SECOND
        slow = struct.pack('<2f', block + second, 1.1)
        fast = struct.pack('<2i', position + 2 * second, position + 2 * second + 1)
        messages.append((at + SECOND - 1, [1, 0, at, SECOND, 0, slow]))
        messages.append((at + SECOND - 1, [1, 1, at, SECOND // 2, 0, fast]))
    for second, *event in events:
        at = start + round(second * SECOND)
        messages.append((at, [2, at, *event]))
    messages.sort(key=lambda item: item[0])
    return b''.join(cbor(message) for _, message in messages)


def to_js(data: bytes) -> str:
    return f"Uint8Array.fromBase64('{base64.b64encode(data).decode()}')"


def runs_shown(page: Firefox) -> list:
    return page.evaluate("[...$('run').options].map((option) => option.text)")


def saved(page: Firefox, button: str) -> list:
    """Click a button. Return the data, as text in base64, and the extension of the file."""
    return page.evaluate(
        "(() => { let found; const original = saveFile;"
        " saveFile = (parts, device, extension) => { found = [parts, extension]; };"
        f" $('{button}').click(); saveFile = original;"
        " const bytes = found[0].flatMap((part) => [...(typeof part === 'string' ?"
        " new TextEncoder().encode(part) : part)]);"
        " return [new Uint8Array(bytes).toBase64(), found[1]]; })()"
    )


def check_runs(page: Firefox, check: Checks):
    two = hello(5 * SECOND) + script_run(10 * SECOND, 1) + script_run(30 * SECOND, 2)
    load(page, two)
    shown = runs_shown(page)
    good = ['All data', '1: demo, at 10.000', '2: demo, at 30.000']
    check('two runs of a script in a recording', shown == good, shown)
    content, extension = saved(page, 'save')
    good = base64.b64decode(content) == two and extension == 'cbor'
    check('the saved recording is the same as the opened one', good)

    page.evaluate("($('run').value = 2, $('run').dispatchEvent(new Event('change')), 0)")
    found = page.evaluate('shownRange()')
    check('a run fills the plots', found == [30, 41.5], found)

    # The device restarts: its time starts again, and so does the number of the run.
    restart = two + hello(2 * SECOND) + script_run(3 * SECOND, 1)
    load(page, restart)
    shown = runs_shown(page)
    good = [
        'All data, start 1 of the device',
        '1: demo, at 10.000, start 1 of the device',
        '2: demo, at 30.000, start 1 of the device',
        'All data, start 2 of the device',
        '1: demo, at 3.000, start 2 of the device',
    ]
    check('a restart of the device in the middle', shown == good, shown)
    found = page.evaluate('[view.recording.runs.map((run) => run.events.length), view.run.start]')
    check('each start has its own events', found == [[16, 8], 2 * SECOND], found)
    content, _ = saved(page, 'save')
    check('all starts are in the saved recording', base64.b64decode(content) == restart)

    # The script was already running at the connection.
    states = [
        [2, 4 * SECOND, 'script', 'run', 7],
        [2, 4 * SECOND, 'script', 'start', 'early'],
    ]
    load(page, hello(6 * SECOND, states) + script_run(20 * SECOND, 8))
    shown = runs_shown(page)
    good = ['All data', '7: early, at 4.000 (not complete)', '8: demo, at 20.000']
    check('a script that is older than the connection', shown == good, shown)

    # The same if these states do not fit into the hello: then they follow it.
    late = b''.join(cbor(state) for state in states)
    load(page, hello(6 * SECOND) + late + script_run(20 * SECOND, 8))
    shown = runs_shown(page)
    check('the same without space in the hello', shown == good, shown)


def check_csv(page: Firefox, check: Checks):
    text = '=1+1 "x"; ä'
    events = [(0.25, 'script', 'print', text), (1.0, 'door', 'open', None), (1.0, 'a', 'b', 2)]
    data = hello(9 * SECOND) + script_run(10 * SECOND, 1, events, 20.5, 123456789)
    load(page, data + script_run(30 * SECOND, 2))
    page.evaluate("($('run').value = 1, $('run').dispatchEvent(new Event('change')), 0)")

    page.evaluate("($('comma').checked = false, 0)")
    content, extension = saved(page, 'save-csv')
    lines = base64.b64decode(content).decode().split('\r\n')
    good = [
        '\ufeff"time (s)","time in the run (s)","slow block (°C)","slow lid (°C)",'
        '"fast position (steps)","events","lost"',
        '10.000000,0.000000,20.5,1.1,123456789,"script run: 1, script start: demo",',
        '10.250000,0.250000,,,,"script print: =1+1 ""x""; ä",',
        '10.500000,0.500000,,,123456790,,',
        '11.000000,1.000000,21.5,1.1,123456791,"door open, a b: 2",',
    ]
    check('the CSV file', lines[:5] == good and extension == 'csv', lines[:5])
    found = [len(lines), lines[-2], lines[-1]]
    check('only the chosen run', found == [27, '21.500000,11.500000,,,123456812,,', ''], found)

    page.evaluate("($('comma').checked = true, 0)")
    lines = base64.b64decode(saved(page, 'save-csv')[0]).decode().split('\r\n')
    good = '11,000000;1,000000;21,5;1,1;123456791;"door open, a b: 2";'
    check('the CSV file with a decimal comma', lines[4] == good, lines[4])


def check_exact(page: Firefox, check: Checks):
    """The CSV file has all digits of the device, and none that only the calculation made."""
    groups = [
        ('int', 'i16', SECOND, [channel('a', '', 0.1), channel('b', '', 0.001, -3.0)]),
        ('long', 'i32', SECOND, [channel('c', '', 0.1)]),
        ('real', 'f32', SECOND, [channel('d', '')]),
        ('scaled', 'f32', SECOND, [channel('e', '', 0.1), channel('f', '', 0.001, 101325.0)]),
    ]
    samples = [
        struct.pack('<4h', 235, 3001, 3, 3000),
        struct.pack('<2i', 2147483647, -7),
        struct.pack('<4f', 16777215.0, 123456.79, math.nan, 0.1),
        struct.pack('<4f', 23.5, 119721736.0, 19.1, 0.5),
    ]
    data = hello(0, groups=groups) + b''.join(
        cbor([1, i, SECOND, SECOND, 0, block]) for i, block in enumerate(samples)
    )
    data += cbor([2, 5 * SECOND, 'm', 'v', 123.4567]) + cbor([2, 6 * SECOND, 'm', 'n', 1234567.25])
    load(page, data)
    page.evaluate("($('comma').checked = false, 0)")
    lines = base64.b64decode(saved(page, 'save-csv')[0]).decode().split('\r\n')
    good = [
        '1.000000,1.000000,23.5,0.001,214748364.7,16777215,2.35,221046.736,,',
        '2.000000,2.000000,0.3,0,-0.7,123456.79,1.91,101325.0005,,',
        '3.000000,3.000000,,,,,,,,',
        '4.000000,4.000000,,,,0.1,,,,',
        '5.000000,5.000000,,,,,,,"m v: 123.4567",',
        '6.000000,6.000000,,,,,,,"m n: 1234567.3",',
    ]
    check('exact numbers in the CSV file', lines[1:-1] == good, lines[1:-1])


def check_incomplete_runs(page: Firefox, check: Checks):
    aborted = [(1.0, 'script', 'print', 'fill'), (2.0, 'script', 'end', 'aborted')]
    data = hello(5 * SECOND) + script_run(10 * SECOND, 1) + script_run(30 * SECOND, 2, aborted)
    # Events of the third run are lost, and the recording ends before the fourth one.
    third = script_run(50 * SECOND, 3)
    data += third + cbor([3, 52 * SECOND, 53 * SECOND, None, 2])
    data += cbor([3, 54 * SECOND, 55 * SECOND, 0, 7]) + script_run(70 * SECOND, 4, EVENTS[:3])
    load(page, data)
    shown = runs_shown(page)
    good = [
        'All data',
        '1: demo, at 10.000',
        '2: demo, at 30.000 (aborted)',
        '3: demo, at 50.000 (not complete)',
        '4: demo, at 1:10.000 (not complete)',
    ]
    check('aborted and incomplete runs have a mark', shown == good, shown)

    choose_run(page, 3)
    color = page.evaluate(
        '(() => { const { plot } = view.panels[1]; const { top } = plot.bbox;'
        ' return [52.5, 56.5].map((time) => [...plot.ctx.getImageData('
        'plot.valToPos(time, "x", true), top + 40, 1, 1).data]); })()'
    )
    good = color[0][0] > color[0][1] + 20 and color[0][3] > 0 and color[1][3] == 0
    check('lost events have a mark on the time axis', good, color)
    lines = base64.b64decode(saved(page, 'save-csv')[0]).decode().split('\r\n')
    marks = [line.split(',')[0] + line[line.index(',"') :] for line in lines if ' until ' in line]
    good = [
        '52.000000,"heater state: heating","2 events until 53.000000 s"',
        '54.000000,"7 samples of slow until 55.000000 s"',
    ]
    check('lost data in the CSV file', marks == good, marks)

    # The connection breaks after the end of the first run.
    done = [(1.0, 'script', 'print', 'fill'), (LENGTH_S, 'script', 'end', 'done')]
    data = hello(5 * SECOND) + script_run(10 * SECOND, 1, done) + hello(60 * SECOND)
    load(page, data + script_run(70 * SECOND, 2, done))
    shown = runs_shown(page)
    good = ['All data', '1: demo, at 10.000', '2: demo, at 1:10.000']
    check('a break after the end does not matter', shown == good, shown)


def choose_run(page: Firefox, index: int):
    page.evaluate(f"($('run').value = {index}, $('run').dispatchEvent(new Event('change')), 0)")
    time.sleep(0.3)


def check_chosen_run(page: Firefox, check: Checks):
    load(page, hello(5 * SECOND) + script_run(10 * SECOND, 1) + script_run(30 * SECOND, 2))
    choose_run(page, 1)
    found = page.evaluate("[...$('events').children].map((item) => item.textContent)")
    good = len(found) == 8 and found[0].startswith('20.000') and found[-1].startswith('10.000')
    check('the list has only the events of the chosen run', good, found)
    page.evaluate("(setFixed([11, 12]), $('live').click(), 0)")
    found = page.evaluate('shownRange()')
    check('"Follow" returns to the chosen run', found == [10, 29.999999], found)


def check_errors(page: Firefox, check: Checks):
    page.evaluate(
        '(window.openFile = (bytes) => readFile({ target: { files: [new File([bytes], "x")] } },'
        ' openRecording), 0)'
    )

    def open_file(data: bytes) -> str:
        page.evaluate(f'(openFile({to_js(data)}), 0)')
        time.sleep(0.5)
        return page.evaluate("$('problem').textContent")

    text = open_file(hello(0, groups=[('empty', 'i16', SECOND, [])]))
    check('a group without channels is refused', 'has no channels' in text, text)
    text = open_file(hello(0))
    check('an old message goes away', text == '', text)

    # A bad file must not end the connection.
    page.evaluate(
        '(window.RealWebSocket = WebSocket, window.WebSocket = class { close() {} },'
        f' connect(), link.socket.onmessage({{ data: {to_js(hello(SECOND))}.buffer }}), 0)'
    )
    text = open_file(b'\x01\x02')
    found = page.evaluate('[link.live, link.recording !== null]')
    good = found == [True, True] and 'hello' in text
    check('a bad file does not end the connection', good, [text, found])


def check_unsaved(page: Firefox, check: Checks):
    """The page is still connected. Its data is only in the memory."""
    page.evaluate(
        '(window.asked = 0, window.answer = false,'
        ' window.confirm = () => { asked++; return answer; }, 0)'
    )
    leave = 'dispatchEvent(new Event("beforeunload", { cancelable: true }))'
    check('the page asks before it closes', page.evaluate(leave) is False)
    page.evaluate(f'(openRecording({to_js(hello(0))}), 0)')
    found = page.evaluate('[asked, link.live]')
    check('"no" keeps the live recording', found == [1, True], found)

    page.evaluate('(link.limit = 1, disconnect(), connect(), 0)')
    found = page.evaluate('[asked, link.recording !== null, link.wanted]')
    check('also after a full recording', found == [2, True, False], found)
    saved(page, 'save')
    check('no question after the recording is saved', page.evaluate(leave) is True)
    page.evaluate('(answer = true, link.recording.savedSize = 0, connect(), 0)')
    found = page.evaluate('[asked, link.recording, link.wanted]')
    check('"yes" starts a new recording', found == [3, None, True], found)
    page.evaluate(
        '(disconnect(), link.limit = RECORDING_LIMIT, window.WebSocket = RealWebSocket, 0)'
    )


def check_large_export(page: Firefox, check: Checks):
    load(page, hello(5 * SECOND) + script_run(10 * SECOND, 1))
    page.evaluate(
        '(window.realCount = countLines, countLines = () => 2e6, asked = 0, answer = false,'
        ' window.files = 0, window.realSave = saveFile, saveFile = () => { files++; }, 0)'
    )
    page.evaluate("($('save-csv').click(), 0)")
    found = page.evaluate('[asked, files]')
    check('a question before a very large file', found == [1, 0], found)
    page.evaluate(
        '(countLines = realCount, saveFile = () => { throw new Error("too large"); },'
        " $('save-csv').click(), 0)"
    )
    text = page.evaluate("$('problem').textContent")
    check('the page says that it cannot save', 'cannot save' in text and 'too large' in text, text)
    page.evaluate('(saveFile = realSave, 0)')


def check_live(page: Firefox, check: Checks):
    """Give the messages to the page as the connection does it."""
    first = [hello(5 * SECOND), cbor([2, 6 * SECOND, 'a', 'b', 1])]
    # The time is later than before, so only the clock of the PC tells the restart.
    second = [hello(900 * SECOND), cbor([2, 901 * SECOND, 'a', 'b', 2])]
    page.evaluate('(disconnect(), link.recording = null, 0)')
    page.evaluate(f"([{', '.join(map(to_js, first + second))}].forEach(receive), 0)")
    found = page.evaluate('link.recording.runs.map((run) => run.events.length)')
    check('a restart while the page is connected', found == [1, 1], found)
    content, _ = saved(page, 'save')
    check('the live data is saved unchanged', base64.b64decode(content) == b''.join(first + second))

    event = cbor([2, 902 * SECOND, 'a', 'b', 'x' * 200])
    page.evaluate(f'(link.limit = link.recording.size + 100, receive({to_js(event)}), 0)')
    found = page.evaluate("[link.live, $('problem').textContent, $('save').disabled]")
    good = found[0] is False and 'is full' in found[1] and found[2] is False
    check('a full recording ends the connection and says so', good, found)
    content, _ = saved(page, 'save')
    good = base64.b64decode(content) == b''.join([*first, *second, event])
    check('the full recording can still be saved', good)


def main():
    check = Checks()
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder, 'telemetry.html')
        file.write_text(bundle(), encoding='utf-8')
        with Firefox() as page:
            page.open(file.as_uri())
            check_runs(page, check)
            check_csv(page, check)
            check_exact(page, check)
            check_incomplete_runs(page, check)
            check_chosen_run(page, check)
            check_live(page, check)
            check_errors(page, check)
            check_unsaved(page, check)
            check_large_export(page, check)
    print(f'{check.failed} failed')
    return check.failed > 0


if __name__ == '__main__':
    sys.exit(main())
