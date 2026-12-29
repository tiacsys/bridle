#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Check the page of the telemetry in a headless Firefox.

Without an option, the script opens a recording with known contents and compares what the page
shows. With --device, it connects the page to a device and watches the live view.
"""

import argparse
import base64
import math
import struct
import sys
import tempfile
import time
from pathlib import Path

from bundle_page import bundle
from firefox import Firefox

# The times of the recording exceed 32 bits in its middle.
START = 2**32 - 10_000_000
SECOND = 1_000_000


def cbor(value) -> bytes:
    """Encode a value. The standard library of Python has no CBOR."""

    def head(major: int, number: int) -> bytes:
        if number < 24:
            return bytes([major << 5 | number])
        size = next(i for i in range(4) if number < 1 << (8 << i))
        return bytes([major << 5 | 24 + size]) + number.to_bytes(1 << size, 'big')

    match value:
        case None | True | False:
            return {None: b'\xf6', True: b'\xf5', False: b'\xf4'}[value]
        case int():
            return head(0, value) if value >= 0 else head(1, -1 - value)
        case float():
            return b'\xfa' + struct.pack('>f', value)
        case bytes():
            return head(2, len(value)) + value
        case str():
            return head(3, len(value.encode())) + value.encode()
        case list():
            return head(4, len(value)) + b''.join(map(cbor, value))
        case dict():
            pairs = (cbor(key) + cbor(item) for key, item in value.items())
            return head(5, len(value)) + b''.join(pairs)
    raise TypeError(value)


def channel(name: str, unit: str, scale: float = 1.0, offset: float = 0.0) -> dict:
    return {'name': name, 'unit': unit, 'scale': scale, 'offset': offset}


# name, struct code, samples in a second, channels, raw values at a time in seconds
GROUPS = [
    (
        'oven',
        'f32',
        'f',
        10,
        [channel('block', '°C'), channel('lid', '°C'), channel('humidity', '%')],
        lambda t: [20.0 + t, 90.0 - t, 40.0],
    ),
    ('motor', 'i32', 'i', 50, [channel('position', 'steps')], lambda t: [round(t * 100000)]),
    (
        'adc',
        'i16',
        'h',
        100,
        [channel(f'in{i}', 'V', 0.5, -1.0) for i in range(4)],
        lambda t: [-100 + 50 * i + round(10 * math.sin(t)) for i in range(4)],
    ),
]
LENGTH_S = 20
# In these seconds a group has no samples: the first one without a message, the second one lost.
SILENT = {1: (5, 6)}
LOST = {2: (12, 14)}
# From this second on, the first group is late by a part of its period. This is not a gap.
LATE_S = 10
LATE_US = 30_000
# Here one sample of the first group is lost, but the time to the next one is normal.
SINGLE_LOSS = START + 15 * SECOND
STATES = [
    [2, START - SECOND, 'oven', 'state', 'off'],
    [2, START - SECOND, 'oven', 'target', 65],
    [2, 0, 'motor', 'homed', None],
]
EVENTS = [
    [2, START + 2 * SECOND, 'script', 'start', 1],
    [2, START + 3 * SECOND, 'oven', 'state', 'heating'],
    # Longer than a line, and it must not become a part of the HTML.
    [2, START + 9 * SECOND, 'script', 'print', '<b>fluid</b> detected after a long time'],
    [2, START + 15 * SECOND, 'script', 'volume', 1.5],
    [2, START + 17 * SECOND, 'motor', 'homed', True],
    # An event can have no value.
    [2, START + 18 * SECOND, 'door', 'open', None],
]
# A state that loses its value is not an event.
RESET = [2, START + 4 * SECOND, 'oven', 'target', None]


def recording() -> tuple[bytes, list]:
    """Return the messages, and for each group its samples as (time in us, values)."""
    messages = []
    expected = []

    for number, (_, _, code, rate, channels, values) in enumerate(GROUPS):
        period = SECOND // rate
        samples = []
        missing = {*range(*SILENT.get(number, (0, 0))), *range(*LOST.get(number, (0, 0)))}
        for second in range(LENGTH_S):
            if second in missing:
                continue
            at = START + second * SECOND
            if number == 0 and second >= LATE_S:
                at += LATE_US
            rows = [values(second + i / rate) for i in range(rate)]
            data = b''.join(struct.pack(f'<{len(row)}{code}', *row) for row in rows)
            messages.append((at + SECOND, [1, number, at, period, 0, data]))
            for i, row in enumerate(rows):
                scaled = [
                    raw * info['scale'] + info['offset']
                    for raw, info in zip(row, channels, strict=True)
                ]
                samples.append((at + i * period, scaled))
        expected.append(samples)
    for number, (first, last) in LOST.items():
        rate = GROUPS[number][3]
        lost = [START + first * SECOND, START + last * SECOND - SECOND // rate]
        messages.append((lost[1], [3, *lost, number, (last - first) * rate]))
    messages.append((SINGLE_LOSS, [3, SINGLE_LOSS, SINGLE_LOSS, 0, 1]))
    messages.append((START + 16 * SECOND, [3, START + 16 * SECOND, START + 16 * SECOND, None, 3]))
    messages += [(event[1], event) for event in [*EVENTS, RESET]]
    messages.sort(key=lambda item: item[0])

    hello = {
        'version': 1,
        'device': 'check',
        'groups': [
            {'name': name, 'type': kind, 'period': SECOND // rate, 'channels': channels}
            for name, kind, _, rate, channels, _ in GROUPS
        ],
        'states': STATES,
        'now': START,
    }
    return b''.join(cbor(message) for message in [[0, hello], *(m for _, m in messages)]), expected


class Checks:
    """Print each check, and count those that failed."""

    def __init__(self):
        self.failed = 0

    def __call__(self, text: str, good: bool, found=''):
        self.failed += not good
        print(f'{"ok  " if good else "FAIL"} {text}' + ('' if good else f': {found}'))


# The number of pixels with one of the colors in a column of a plot. The color of a line at its
# border is a mixture, so a pixel only has to be near the color.
COUNT_PIXELS = '''
function pixels(panel, seconds, names) {
    const { plot } = view.panels[panel];
    const { top, height } = plot.bbox;
    const x = Math.round(plot.valToPos(seconds, "x", true));
    const data = plot.ctx.getImageData(x - 1, top, 3, height).data;
    const wanted = names.map((name) => view.colors[name].match(/[\\d.]+/g).map(Number));
    let count = 0;
    for (let i = 0; i < data.length; i += 4) {
        count += wanted.some((color) => [0, 1, 2].every(
            (part) => Math.abs(color[part] - data[i + part]) < 24));
    }
    return count;
}
'''


def load(page: Firefox, data: bytes):
    text = base64.b64encode(data).decode()
    page.evaluate(f"openRecording(Uint8Array.fromBase64('{text}'), 'check')")
    time.sleep(0.5)


def check_recording(page: Firefox, check: Checks):
    data, expected = recording()
    load(page, data)
    page.evaluate(f'(window.eval({COUNT_PIXELS!r}), 0)')
    end = START + LENGTH_S * SECOND

    check('no problem is shown', page.evaluate("$('problem').hidden"))
    check('the name of the device', page.evaluate("$('device').textContent") == 'check')

    for number, samples in enumerate(expected):
        name = GROUPS[number][0]
        times, values = page.evaluate(
            f'[view.run.groups[{number}].time, view.run.groups[{number}].values]'
        )
        rows = list(zip(times, *values, strict=True))
        full = [row for row in rows if row[1] is not None]
        near = len(full) == len(samples) and all(
            abs(row[0] - at / 1e6) < 1e-6
            and all(math.isclose(a, b, abs_tol=1e-4) for a, b in zip(row[1:], good, strict=True))
            for row, (at, good) in zip(full, samples, strict=True)
        )
        check(f'{name}: {len(samples)} samples with their times and values', near, len(full))

        gaps = [row[0] - START / 1e6 for row in rows if row[1] is None]
        ranges = [r[number] for r in (SILENT, LOST) if number in r]
        if number == 0:
            ranges = [(15, 15.1)]
        good = len(gaps) == len(ranges) and all(
            first - 1 < gap < last for gap, (first, last) in zip(gaps, ranges, strict=True)
        )
        check(f'{name}: {len(ranges)} gap(s)', good, gaps)

    # Two units in the first group: a plot for each of them
    panels = page.evaluate('view.panels.map((p) => p.plot.series.length - 1)')
    check('a plot for each group and unit', panels == [2, 1, 1, 4], panels)

    curves = '["series-1", "series-2", "series-3", "series-4"]'

    def pixels(panel: int, second: float, names: str = curves) -> int:
        return page.evaluate(f'pixels({panel}, {START / 1e6 + second}, {names})')

    check('curve where the samples are', pixels(2, 4.5) > 0 and pixels(3, 10.5) > 0)
    check('no curve in a gap', pixels(2, 5.5) == 0 and pixels(3, 13) == 0)
    fill = page.evaluate(
        f'[...view.panels[3].plot.ctx.getImageData(view.panels[3].plot.valToPos('
        f'{START / 1e6 + 12.3}, "x", true), view.panels[3].plot.bbox.top + 40, 1, 1).data]'
    )
    check('a red area for lost data', fill[0] > fill[1] + 20 and fill[3] > 0, fill)
    for event in EVENTS:
        second = (event[1] - START) / 1e6
        lines = [pixels(panel, second, '["event"]') for panel in range(4)]
        check(f'a line in each plot at {second:.0f} s', all(n > 30 for n in lines), lines)
    lines = [pixels(panel, second, '["event"]') for panel in range(4) for second in (4, 7.3)]
    check('no line without an event', all(n < 10 for n in lines), lines)

    shown = page.evaluate("[...$('events').children].map((item) => item.textContent)")
    good = [
        # The recording starts at 71 minutes and 24.967 s.
        '71:39.967script volume: 1.5' in shown,
        '71:42.967door open' in shown,
        '71:33.967script print: <b>fluid</b> detected after a long time' in shown,
        len(shown) == len(EVENTS),
    ]
    check('the list of events', all(good), shown)
    states = page.evaluate("$('states').textContent")
    check('the newest states', states == 'oven stateheatingoven target–motor homedtrue', states)
    lost = page.evaluate("$('lost').textContent")
    check('the number of lost data', lost == 'Lost: 201 samples, 3 events', lost)
    check('the end of the recording', page.evaluate('view.run.end') == end - SECOND // 100)

    count = page.evaluate('view.run.messages.length')
    load(page, data[:-3])
    text = page.evaluate("$('problem').textContent")
    check('an incomplete recording is reported', 'not complete' in text, text)

    # 0xff is no start of an item. All messages before it are good.
    last = cbor([2, end, 'door', 'open', None])
    load(page, data + b'\xff' + last)
    found = page.evaluate("[view.run.messages.length, $('problem').textContent]")
    good = found[0] == count and f'before byte {len(data)}' in found[1]
    check('the good part of a damaged recording', good, found)
    load(page, data + cbor([1, 0, 'x', 1, 0, b'']) + last)
    found = page.evaluate("[view.run.messages.length, $('problem').textContent]")
    good = found[0] == count and f'before byte {len(data)}' in found[1]
    check('the good part before a message without a valid time', good, found)

    text = page.evaluate(
        '(() => { try { openRecording(new Uint8Array([1, 2, 3])); return ""; }'
        ' catch (error) { return error.message; } })()'
    )
    check('another file is refused', 'hello' in text, text)


def small_hello(now: int, states=(), version: int = 1) -> bytes:
    channels = [channel('one', 'V')]
    groups = [{'name': 'numbers', 'type': 'i16', 'period': SECOND, 'channels': channels}]
    content = {'version': version, 'device': 'small', 'groups': groups, 'states': list(states)}
    return cbor([0, {**content, 'now': now}])


def shown_events(page: Firefox) -> list:
    return page.evaluate('view.run.events.map((event) => [event.time / 1e6, formatEvent(event)])')


def check_late_states(page: Firefox, check: Checks):
    """States that do not fit into the hello follow it with their old times."""
    data = small_hello(100 * SECOND, [[2, 40 * SECOND, 'a', 'first', 1]]) + b''.join(
        cbor(event)
        for event in (
            [2, 50 * SECOND, 'a', 'second', 2],
            [2, 0, 'a', 'never', None],
            # This event got its time directly before the hello.
            [2, 100 * SECOND - 1000, 'b', 'early', 3],
            [2, 101 * SECOND, 'a', 'never', 4],
        )
    )
    load(page, data)
    found = shown_events(page)
    good = [[99.999, 'b early: 3'], [101, 'a never: 4']]
    check('old states after the hello are not events', found == good, found)
    text = page.evaluate("$('states').textContent")
    check('but they are states', text == 'a first1a second2a never4', text)

    # "second" is the same after a new connection, and "third" changed while there was none.
    data += small_hello(200 * SECOND) + b''.join(
        cbor(event)
        for event in (
            [2, 50 * SECOND, 'a', 'second', 2],
            [2, 150 * SECOND, 'a', 'third', 5],
            [2, 201 * SECOND, 'a', 'second', 6],
        )
    )
    load(page, data)
    found = shown_events(page)
    good += [[150, 'a third: 5'], [201, 'a second: 6']]
    check('the same after a second hello', found == good, found)


def check_restart(page: Firefox, check: Checks):
    def part(now: int, value: int) -> bytes:
        block = [1, 0, now, SECOND, 0, struct.pack('<h', value)]
        return small_hello(now) + cbor(block) + cbor([2, now + SECOND, 'a', 'b', value])

    load(page, part(100 * SECOND, 7) + part(5 * SECOND, 8))
    found = page.evaluate('[view.run.groups[0].time, view.run.groups[0].values, view.run.breaks]')
    check('the data after a restart of the device', found == [[5], [[8]], []], found)
    text = page.evaluate("$('problem').textContent")
    check('the page tells the restart', 'started again' in text, text)


def check_version(page: Firefox, check: Checks):
    other = small_hello(9 * SECOND, version=2)
    text = base64.b64encode(other).decode()
    text = page.evaluate(
        f"(() => {{ try {{ openRecording(Uint8Array.fromBase64('{text}'));"
        ' return ""; } catch (error) { return error.message; } })()'
    )
    check('a recording of another version is refused with its number', 'version 2' in text, text)

    # The time of the second hello is later, and then earlier: a restart of the device.
    for now in (5, 100):
        good_part = small_hello(now * SECOND) + cbor([2, (now + 1) * SECOND, 'a', 'b', 1])
        load(page, good_part + other)
        found = page.evaluate("[view.run.events.length, $('problem').textContent]")
        good = found[0] == 1 and 'version 2' in found[1] and f'byte {len(good_part)}' in found[1]
        check(f'the data before another version, start at {now} s', good, found)


def check_labels(page: Firefox, check: Checks):
    """Many events in the 30 s that the live view shows."""
    kinds = [(1, 'run'), (1, 'start'), (1, 'heater'), (1, 'pump')]
    kinds += [(3 + i, f'step with a long text {i}') for i in range(20)]
    kinds += [(29, 'last step'), (29, 'end')]
    load(
        page,
        small_hello(0)
        + b''.join(cbor([2, second * SECOND, 'script', kind, 1]) for second, kind in kinds)
        + cbor([2, 30 * SECOND, 'x', 'y', None]),
    )
    page.evaluate("($('window').value = '30', setFixed(null), 0)")
    time.sleep(0.5)
    boxes = page.evaluate(
        "[...$('strip').children].map((label) => { const text = label.firstChild;"
        ' const { left, right, top } = text.getBoundingClientRect();'
        ' return [text.textContent, left, right, top]; })'
    )
    shown = [box[0] for box in boxes]
    missing = [kind for _, kind in kinds if f'script {kind}: 1' not in shown]
    check('each event has a label', not missing, missing)
    covered = [
        (one[0], other[0])
        for i, one in enumerate(boxes)
        for other in boxes[i + 1 :]
        if one[3] == other[3] and one[2] > other[1] + 1
    ]
    check('no label covers another one', not covered, covered)


# A WebSocket that does what the check says
FAKE_SOCKET = """
window.sockets = [];
window.RealWebSocket = WebSocket;
window.WebSocket = class { constructor() { sockets.push(this); } close() {} };
"""
REFUSED = "sockets.at(-1).onclose({ code: 4000, reason: 'busy' })"


def check_lost_connection(page: Firefox, check: Checks):
    def state() -> list:
        return page.evaluate("[$('state').textContent, link.wanted, sockets.length]")

    page.evaluate(f'(window.eval({FAKE_SOCKET!r}), disconnect(), connect(), {REFUSED}, 0)')
    found = state()
    check('a first connection can be refused', found == ['Refused', False, 1], found)

    hello = base64.b64encode(small_hello(5 * SECOND)).decode()
    page.evaluate(
        f"(connect(), sockets.at(-1).onmessage({{ data:"
        f" Uint8Array.fromBase64('{hello}').buffer }}),"
        ' sockets.at(-1).onclose({ code: 1006 }), 0)'
    )
    # The page tries again after 2 s, but the device still has the lost connection.
    for number in (3, 4):
        time.sleep(2.3)
        page.evaluate(f'({REFUSED}, 0)')
        found = state()
        good = 'Waiting' in found[0] and found[1:] == [True, number]
        check(f'the page waits for the place, try {number - 2}', good, found)
    page.evaluate('(link.busyUntil = performance.now(), 0)')
    time.sleep(2.3)
    page.evaluate(f'({REFUSED}, 0)')
    found = state()
    check('but not forever', found == ['Refused', False, 5], found)
    page.evaluate('(window.WebSocket = RealWebSocket, 0)')


def check_device(page: Firefox, check: Checks, address: str, seconds: float):
    page.evaluate(f"($('address').value = '{address}', disconnect(), connect(), 0)")
    lags = []
    deadline = time.monotonic() + seconds
    time.sleep(2)
    while time.monotonic() < deadline:
        state = page.evaluate(
            "[$('state').textContent, link.live ? performance.now() / 1e3 -"
            " (link.offset + view.run.end) / 1e6 : null]"
        )
        if state[1] is None:
            check('the page is connected', False, state[0])
            return
        lags.append(state[1])
        time.sleep(1)
    part = max(1, len(lags) // 4)
    begin, finish = (sorted(part_of)[part // 2] for part_of in (lags[:part], lags[-part:]))
    counts = page.evaluate(
        '[view.run.messages.length, view.run.groups.map((g) => g.time.length),'
        ' view.run.events.length, view.run.losses.length]'
    )
    print(f'     {seconds:.0f} s: messages, samples, events, losses: {counts}')
    print(f'     delay: first {begin:.3f} s, last {finish:.3f} s, worst {max(lags):.3f} s')
    check('messages arrive', counts[0] > seconds, counts)
    check('the delay does not grow', finish < begin + 0.2)
    check('nothing is lost', counts[3] == 0, counts[3])


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--device', metavar='HOST:PORT', help='watch this device')
    parser.add_argument('--time', type=float, default=20, help='seconds to watch the device')
    parser.add_argument('--recording', type=Path, help='only open this recording')
    parser.add_argument('--screenshot', type=Path, help='save a picture of the page (PNG)')
    parser.add_argument('--dark', action='store_true', help='use the dark colors')
    args = parser.parse_args()
    check = Checks()

    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder, 'telemetry.html')
        file.write_text(bundle(), encoding='utf-8')
        with Firefox(dark=args.dark) as page:
            page.open(file.as_uri())
            if args.device:
                check_device(page, check, args.device, args.time)
            elif args.recording:
                load(page, args.recording.read_bytes())
                check('no problem is shown', page.evaluate("$('problem').hidden"))
            else:
                check_recording(page, check)
                check_late_states(page, check)
                check_restart(page, check)
                check_version(page, check)
                check_labels(page, check)
                check_lost_connection(page, check)
                load(page, recording()[0])
            if args.screenshot:
                page.screenshot(args.screenshot)
    print(f'{check.failed} failed')
    return check.failed > 0


if __name__ == '__main__':
    sys.exit(main())
