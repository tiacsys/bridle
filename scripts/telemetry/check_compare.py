#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Check how the telemetry page compares two runs, in a headless Firefox.

The script generates two runs with known differences. It reads the times and the curves from the
page. With --screenshot, it also saves a picture of the comparison.
"""

import argparse
import base64
import struct
import sys
import tempfile
import time
from pathlib import Path

from bundle_page import bundle
from check_page import SECOND, Checks, cbor, channel, load
from check_recording import hello, saved, script_run, to_js
from firefox import Firefox

START_A = 10 * SECOND
# More than 32 bits, and not at the same part of a second
START_B = 2**32 + 123_456

# Compared with EVENTS: "heating" is 0.1 s earlier, the second "step" 0.25 s later, "fluid" is
# missing, and "volume" is new.
EVENTS_B = [
    (1.0, 'script', 'print', 'fill'),
    (1.9, 'heater', 'state', 'heating'),
    (3.0, 'script', 'print', 'step'),
    (5.25, 'script', 'print', 'step'),
    (8.0, 'measure', 'volume', 2),
    (10.0, 'script', 'end', 'done'),
]
AT_START = [
    ['script start: demo', '0.000', '0.000', '0.000'],
    ['script print: fill', '1.000', '1.000', '0.000'],
    ['heater state: heating', '2.000', '1.900', '-0.100'],
    ['script print: step', '3.000', '3.000', '0.000'],
    ['script print: step (2)', '5.000', '5.250', '+0.250'],
    ['measure fluid: true', '7.000', '–', '–'],
    ['measure volume: 2', '–', '8.000', '–'],
    ['script end: done', '10.000', '10.000', '0.000'],
]
AT_SECOND_STEP = [
    ['script start: demo', '-5.000', '-5.250', '-0.250'],
    ['script print: fill', '-4.000', '-4.250', '-0.250'],
    ['heater state: heating', '-3.000', '-3.350', '-0.350'],
    ['script print: step', '-2.000', '-2.250', '-0.250'],
    ['script print: step (2)', '0.000', '0.000', '0.000'],
    ['measure fluid: true', '2.000', '–', '–'],
    ['measure volume: 2', '–', '2.750', '–'],
    ['script end: done', '5.000', '4.750', '-0.250'],
]


def recordings() -> tuple[bytes, bytes]:
    first = hello(START_A - SECOND) + script_run(START_A, 1)
    second = hello(START_B - SECOND) + script_run(START_B, 4, EVENTS_B, block=25.0)
    return first, second


def choose(page: Firefox, name: str, value: str):
    page.evaluate(
        f"($('{name}').value = {value!r}, $('{name}').dispatchEvent(new Event('change')), 0)"
    )
    # The page draws at its next refresh.
    time.sleep(0.3)


def open_second(page: Firefox, data: bytes):
    page.evaluate(f"(openSecond({to_js(data)}, 'second'), 0)")
    time.sleep(0.3)


def table(page: Firefox) -> list:
    return page.evaluate(
        "[...$('differences').rows].map((row) => [...row.cells].map((cell) => cell.textContent))"
    )


def options(page: Firefox, name: str) -> list:
    return page.evaluate(f"[...$('{name}').options].map((option) => option.text)")


def curve(page: Firefox, series: int) -> list:
    """The samples of a series in the first plot, as (time, value)."""
    found = page.evaluate(
        f'(() => {{ const {{ data }} = view.panels[0].plot; return data[0].flatMap((time, i) =>'
        f' data[{series}][i] == null ? [] : [[time, data[{series}][i]]]); }})()'
    )
    return [(round(time, 6), round(value, 3)) for time, value in found]


def check_two_recordings(page: Firefox, check: Checks):
    first, second = recordings()
    load(page, first)
    open_second(page, second)
    found = table(page)
    check('the events, aligned at the start of the script', found == AT_START, found)
    check('no problem is shown', page.evaluate("$('problem').hidden"))
    labels = page.evaluate('view.panels[0].plot.series.map((one) => one.label)')
    check('both runs are in a plot', labels[1:] == ['block A', 'lid A', 'block B', 'lid B'], labels)
    good = [(float(i), 20.0 + i) for i in range(12)]
    check('the curve of the first run', curve(page, 1) == good, curve(page, 1))
    good = [(float(i), 25.0 + i) for i in range(12)]
    check('the curve of the second run', curve(page, 3) == good, curve(page, 3))

    found = page.evaluate(
        "[...$('strip').children].map((label) => [label.textContent, label.offsetLeft -"
        " view.panels[0].plot.valToPos(0, 'x')])"
    )
    ends = [x for text, x in found if text == 'script end: done']
    place = page.evaluate(
        "view.panels[0].plot.valToPos(10, 'x') - view.panels[0].plot.valToPos(0, 'x')"
    )
    left = found[0][1] if found else None
    good = len(ends) == 1 and abs(ends[0] - left - place) < 3
    check('the labels are above their lines', good, found)

    names = options(page, 'align')
    good = ['Start of the script', *(row[0] for row in AT_START if row[3] != '–')]
    check('only common events can align the runs', names == good, names)
    choose(page, 'align', '2 script print: step')
    found = table(page)
    check('the events, aligned at the second "step"', found == AT_SECOND_STEP, found)
    good = [(i - 5.25, 25.0 + i) for i in range(12)]
    check('the curve moves with the event', curve(page, 3) == good, curve(page, 3))

    choose(page, 'other', '-1')
    found = page.evaluate("[$('comparison').hidden, view.panels[0].plot.series.length]")
    check('the comparison can end', found == [True, 3], found)


def check_one_recording(page: Firefox, check: Checks):
    later = START_A + 100 * SECOND
    data = recordings()[0] + script_run(later, 2, EVENTS_B)
    load(page, data)
    choose(page, 'run', '1')
    choose(page, 'other', '2')
    check('two runs in one recording', table(page) == AT_START, table(page))

    # The device restarts, and its time starts again.
    load(page, recordings()[0] + hello(SECOND) + script_run(2 * SECOND, 1, EVENTS_B))
    choose(page, 'run', '1')
    choose(page, 'other', '3')
    check('two runs with a restart between them', table(page) == AT_START, table(page))


def script(start: int, events: list, name: str = 'demo', number: int = 1) -> bytes:
    """The events of a run of a script, in this order, without samples."""
    messages = [[2, start, 'script', 'run', number], [2, start, 'script', 'start', name]]
    for second, *event in events:
        at = start + round(second * SECOND)
        messages.append([3, at, at, None, 1] if event == ['lost'] else [2, at, *event])
    return b''.join(cbor(message) for message in messages)


def notes(page: Firefox) -> list:
    return page.evaluate("[...$('notes').children].map((note) => note.textContent)")


def prints(*items) -> list:
    return [(second, 'script', 'print', text) for second, text in items]


DONE = (12.0, 'script', 'end', 'done')
CYCLES = prints((1, 'fill'), (2, 'full'), (5, 'fill'), (6.2, 'full'), (9, 'fill'), (10.1, 'full'))


def check_missing_events(page: Firefox, check: Checks):
    """A pair must not look certain if events can be missing before it."""
    first = hello(0) + script(5 * SECOND, [*CYCLES, DONE])

    def compare(second: bytes) -> dict:
        load(page, first)
        open_second(page, second)
        return {row[0]: row[1:] for row in table(page)}

    # The first "full" is lost.
    found = compare(hello(0) + script(5 * SECOND, [CYCLES[0], (2, 'lost'), *CYCLES[2:], DONE]))
    good = {
        'script start: demo': ['0.000', '0.000', '0.000'],
        'script print: fill': ['1.000', '1.000', '0.000'],
        'script print: full': ['2.000', '6.200', '?'],
        'script print: fill (2)': ['5.000', '5.000', '?'],
        'script print: full (2)': ['6.200', '10.100', '?'],
        'script print: fill (3)': ['9.000', '9.000', '?'],
        'script print: full (3)': ['10.100', '–', '–'],
        'script end: done': ['12.000', '12.000', '0.000'],
    }
    check('a lost event makes the later pairs uncertain', found == good, found)
    text = '\n'.join(notes(page))
    good = 'B (1: demo, at 5.000 (not complete), second): lost events at 2.000 s.' in text
    check('a note tells the lost event', good and '? =' in text, text)
    names = options(page, 'align')
    good = ['Start of the script']
    good += ['script start: demo', 'script print: fill', 'script end: done']
    check('an uncertain event cannot align the runs', names == good, names)
    rows = base64.b64decode(saved(page, 'save-table')[0]).decode().split('\r\n')
    good = [
        '\ufeff"event","A (s)","B (s)","B - A (s)","note"',
        '"script start: demo",0.000000,0.000000,0.000000,',
        '"script print: fill",1.000000,1.000000,0.000000,',
        '"script print: full",2.000000,6.200000,,"uncertain"',
    ]
    check('the table as a CSV file', rows[:4] == good, rows[:4])
    good = (
        '"script print: full (3)",10.100000,,,"not in B"' in rows
        and 'lost events at 2.000' in rows[9]
    )
    check('the notes are in this file', good, rows)

    # B connected in the middle of the script.
    states = [[2, 5 * SECOND, 'script', 'run', 1], [2, 5 * SECOND, 'script', 'start', 'demo']]
    late = script(5 * SECOND, [*CYCLES[2:], DONE])
    late = late[len(script(5 * SECOND, [])) :]
    found = compare(hello(8 * SECOND, states) + late)
    marks = {row[-1] for text, row in found.items() if 'print' in text}
    check('a late connection: no pair of a repeated text is certain', marks <= {'?', '–'}, found)
    text = '\n'.join(notes(page))
    check('a note tells the late connection', 'connected at 3.000 s' in text, text)

    # No connection for some time in B.
    start = 5 * SECOND
    whole = script(start, [*CYCLES, DONE])
    before = script(start, [*CYCLES[:2], (2.5, 'm', 'n', 1)])
    found = compare(hello(0) + before + hello(start + 4 * SECOND) + late)
    good = found['script print: full'][-1] == '0.000' and found['script print: full (2)'][-1] == '?'
    check('a break: only the pairs before it are certain', good, found)
    text = '\n'.join(notes(page))
    check('a note tells the break', 'no connection from 2.500 s to 4.000 s' in text, text)
    found = compare(hello(0) + whole)
    good = not notes(page) and all(row[-1] == '0.000' for row in found.values())
    check('complete runs have no notes', good, [found, notes(page)])

    found = compare(hello(0) + script(start, CYCLES[:3]))
    text = '\n'.join(notes(page))
    good = 'end of the script is not in the data' in text
    check('the end of B is missing: the pairs before it are certain', good, text)
    good = found['script print: fill (2)'][-1] == '0.000'
    check('and their differences are there', good, found)


def check_different_steps(page: Firefox, check: Checks):
    """After a gap, a text that is there once is not certain either."""

    def compare(first: bytes, second: bytes) -> dict:
        load(page, hello(0) + first)
        open_second(page, hello(0) + second)
        return {row[0]: row[1:] for row in table(page)}

    # A was aborted after the first cycle, B lost the first two.
    aborted = script(5 * SECOND, [*CYCLES[:2], (4.0, 'script', 'end', 'aborted')])
    lost = script(5 * SECOND, [(1, 'lost'), (6.2, 'lost'), *CYCLES[4:], DONE])
    found = compare(aborted, lost)
    good = found['script print: fill'] == ['1.000', '9.000', '?']
    good = good and found['script print: full'] == ['2.000', '10.100', '?']
    check('the only cycle of A and the last one of B', good, found)

    # The loop has another number of cycles in B, and the first "retry" is lost.
    one = script(5 * SECOND, [*prints((1, 'fill'), (3, 'retry')), DONE])
    two = script(5 * SECOND, [*prints((1, 'fill')), (3, 'lost'), *prints((8, 'retry')), DONE])
    found = compare(one, two)
    good = {
        'script start: demo': ['0.000', '0.000', '0.000'],
        'script print: fill': ['1.000', '1.000', '0.000'],
        'script print: retry': ['3.000', '8.000', '?'],
        'script end: done': ['12.000', '12.000', '0.000'],
    }
    check('another number of cycles: the start and the end are certain', found == good, found)

    # Many losses must not hide the table.
    steps = [step for i in range(50) for step in ((i + 0.1, 'lost'), *prints((i + 0.2, f's{i}')))]
    compare(one, script(5 * SECOND, [*steps, (60.0, 'script', 'end', 'done')]))
    text = notes(page)
    good = len(text) == 2 and 'at 0.100 s and 49 more times. 50 events are missing' in text[0]
    check('one note for all losses', good, text)


def check_choice(page: Firefox, check: Checks):
    """The page prefers the newest complete runs of the same script."""

    def selected() -> list:
        return page.evaluate("['run', 'other'].map((id) => $(id).selectedOptions[0].text)")

    aborted = [CYCLES[0], (3.0, 'script', 'end', 'aborted')]
    first = hello(0) + script(5 * SECOND, [*CYCLES, DONE], 'demo', 1)
    first += script(20 * SECOND, [*CYCLES, DONE], 'demo', 2) + script(
        40 * SECOND, aborted, 'demo', 3
    )
    second = hello(0) + script(5 * SECOND, [*CYCLES, DONE], 'demo', 1)
    second += script(20 * SECOND, [DONE], 'other', 2)
    load(page, first)
    open_second(page, second)
    good = ['2: demo, at 20.000, check', '1: demo, at 5.000, second']
    check('the newest complete runs of the same script', selected() == good, selected())
    # The newest start of the device has no script.
    load(page, first + hello(SECOND))
    open_second(page, second)
    good = ['2: demo, at 20.000, start 1 of the device, check', '1: demo, at 5.000, second']
    check('also from an earlier start of the device', selected() == good, selected())

    # The newest run is the prompt.
    prompt = (
        [2, 80 * SECOND, 'script', 'prompt', 'prompt'],
        [2, 81 * SECOND, 'script', 'end', 'done'],
    )
    prompt = b''.join(cbor(event) for event in prompt)
    load(page, hello(0) + script(40 * SECOND, aborted) + prompt)
    open_second(page, hello(0) + script(40 * SECOND, aborted) + prompt)
    good = ['1: demo, at 40.000 (aborted), check', '1: demo, at 40.000 (aborted), second']
    check('a script is better than the prompt', selected() == good, selected())

    open_second(page, hello(0) + script(20 * SECOND, [DONE], 'other', 2))
    text = '\n'.join(notes(page))
    check('a note tells different names', 'different names: "demo" and "other"' in text, text)
    marks = page.evaluate("[...document.querySelectorAll('.comparing')].map((one) => one.hidden)")
    check('A and B are at the selections', not any(marks), marks)


def check_states(page: Firefox, check: Checks):
    """The reset of a state is not an event, and values are compared with all digits."""
    events = [
        (1.0, 'm', 'v', 123.4567),
        (2.0, 'heater', 'state', 'on'),
        (3.0, 'heater', 'state', None),
        (4.0, 'door', 'open', None),
        (5.0, 'script', 'start', None),
        (5.0, 'script', 'end', 'done'),
    ]
    load(page, hello(0) + script(5 * SECOND, events))
    open_second(page, hello(0) + script(5 * SECOND, [(1.0, 'm', 'v', 123.4611), *events[1:]]))
    found = [row[0] for row in table(page)]
    good = ['script start: demo', 'm v: 123.4567', 'm v: 123.4611', 'heater state: on', 'door open']
    check('the table has all digits and no reset', found == [*good, 'script end: done'], found)
    found = page.evaluate("[...$('strip').children].map((label) => label.textContent)")
    good = 'heater state' not in found and 'script start' not in found and 'door open' in found
    check('no label for a reset', good, found)


def check_equal_names(page: Firefox, check: Checks):
    groups = [('adc', 'i16', SECOND, [channel('p', 'bar'), channel('p', 'bar')])] * 2
    data = hello(0, groups=groups) + b''.join(
        cbor([1, i, SECOND, SECOND, 0, struct.pack('<2h', 10 * i + 1, 10 * i + 2)]) for i in (0, 1)
    )
    load(page, data)
    open_second(page, data)
    found = page.evaluate(
        'view.panels.map(({ plot }) => plot.data.slice(1).map((values) => values[0]))'
    )
    good = found == [[1, 2, 1, 2], [11, 12, 11, 12]]
    check('groups and channels with the same name', good, found)


# The number of pixels with the color of the first curve near a point of the first plot
NEAR = '''
function near(seconds, value) {
    const { plot } = view.panels[0];
    const x = Math.round(plot.valToPos(seconds, "x", true));
    const y = Math.round(plot.valToPos(value, "y", true));
    const { data } = plot.ctx.getImageData(x - 10, y - 4, 20, 8);
    const wanted = view.colors["series-1"].match(/[\\d.]+/g).map(Number);
    let count = 0;
    for (let i = 0; i < data.length; i += 4) {
        count += [0, 1, 2].every((part) => Math.abs(wanted[part] - data[i + part]) < 24);
    }
    return count;
}
'''


def check_gaps(page: Firefox, check: Checks):
    """The samples of the other run must not close a gap."""
    groups = [('pump', 'i16', SECOND // 10, [channel('position', 'steps')])]

    start = 5 * SECOND

    def blocks(value: int, seconds: tuple, shift: float = 0) -> bytes:
        data = struct.pack('<10h', *[value] * 10)
        times = [start + round((second + shift) * SECOND) for second in seconds]
        return b''.join(cbor([1, 0, time, SECOND // 10, 0, data]) for time in times)

    # A sends nothing from 3 s to 6 s. B loses the samples from 4 s to 5 s, at other times.
    begin = hello(0, groups=groups) + script(start, [])
    first = begin + blocks(10, (0, 1, 2, 6, 7, 8))
    lost = cbor([3, start + 4_037_000, start + 4_937_000, 0, 10])
    second = begin + blocks(30, (0, 1, 2, 3), 0.037) + lost + blocks(30, (5, 6, 7), 0.037)
    load(page, first)
    open_second(page, second)
    page.evaluate(f'(window.eval({NEAR!r}), 0)')

    def drawn(value: int, times: tuple) -> list:
        return [page.evaluate(f'near({time}, {value})') > 0 for time in times]

    found = drawn(10, (1.5, 3.2, 4.0, 4.5, 5.5, 5.8, 7.5))
    good = [True, False, False, False, False, False, True]
    check('a gap of A stays open', found == good, found)
    found = drawn(30, (1.5, 3.5, 4.3, 4.5, 4.7, 5.5, 7.5))
    good = [True, True, False, False, False, True, True]
    check('lost data of B stays open', found == good, found)
    found = page.evaluate(
        '(() => { const { plot } = view.panels[0]; const row = plot.data[0].findIndex((time) =>'
        ' time > 4.4); return plot.series.slice(1).map((one, i) =>'
        ' one.value(plot, plot.data[i + 1][row], i + 1, row)); })()'
    )
    check('the legend shows no value in a gap', found == ['–', '–'], found)


def check_restart(page: Firefox, check: Checks):
    """The device restarts while the user compares."""
    first = hello(0) + script(5 * SECOND, [*CYCLES, DONE])
    page.evaluate(
        f'(disconnect(), link.recording = null, receive({to_js(hello(0))}),'
        f' receive({to_js(cbor([2, SECOND, "a", "b", 1]))}), 0)'
    )
    open_second(page, first)
    page.evaluate(
        f"(chooseOther([...$('other').options].length - 2), receive({to_js(hello(10))}), 0)"
    )
    time.sleep(0.3)
    found = page.evaluate(
        "[view.other !== null, view.second !== null, $('problem').textContent,"
        ' link.recording.runs.length]'
    )
    good = found[:2] == [True, True] and 'started again' in found[2] and found[3] == 2
    check('a restart keeps the comparison and tells it', good, found)
    page.evaluate('(disconnect(), link.recording = null, 0)')


def check_without_script(page: Firefox, check: Checks):
    def events(start: int, shift: int) -> bytes:
        return hello(start) + b''.join(
            cbor([2, start + at, 'door', 'open', number])
            for at, number in ((SECOND, 1), (3 * SECOND + shift, 2))
        )

    load(page, events(5 * SECOND, 0))
    open_second(page, events(50 * SECOND, 1500))
    found = table(page)
    good = [['door open: 1', '1.000', '1.000', '?'], ['door open: 2', '3.000', '3.002', '?']]
    check('without a script, no pair is certain', found == good, found)
    found = options(page, 'align')
    check('and no event can align the data', found == ['No certain event'], found)
    text = notes(page)
    good = len(text) == 4 and all('not a run of a script' in note for note in text[:2])
    check('the notes say why', good, text)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--screenshot', type=Path, help='save a picture of the page (PNG)')
    args = parser.parse_args()
    check = Checks()
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder, 'telemetry.html')
        file.write_text(bundle(), encoding='utf-8')
        with Firefox() as page:
            page.open(file.as_uri())
            check_two_recordings(page, check)
            check_one_recording(page, check)
            check_without_script(page, check)
            check_missing_events(page, check)
            check_different_steps(page, check)
            check_choice(page, check)
            check_states(page, check)
            check_equal_names(page, check)
            check_gaps(page, check)
            check_restart(page, check)
            if args.screenshot:
                first, second = recordings()
                load(page, first)
                open_second(page, second)
                page.screenshot(args.screenshot)
    print(f'{check.failed} failed')
    return check.failed > 0


if __name__ == '__main__':
    sys.exit(main())
