#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Show how much RAM and flash Reins needs, and what for.

Without arguments, this builds the samples below for the smallest board that
Reins supports, and fails if one of them needs more memory than allowed. With the
folder of a build, it only reports on that one.

The figures come from the map file of the linker. Every byte of a memory region
belongs to exactly one part of the report, so the parts always add up to the
total. What no rule knows is in one of the parts that start with "Rest".

The size report of Zephyr (west build -t ram_report) sorts by source file. It has
no part for stacks, and shows neither apps nor changes.
"""

import argparse
import json
import re
import subprocess
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

from elftools.elf.elffile import ELFFile

KB = 1024

BOARD = 'rpi_pico/rp2040/bbe'

# One display with keys, one with touch
SHIELDS = ('waveshare_pico_lcd_1_3', 'waveshare_pico_restouch_lcd_2_8')

# The samples, and the most memory that they may need. None means no limit.
SAMPLES = {
    # A small app with the defaults of Reins: two pages, buttons, launcher, status bar
    'tutorials/second_page': {'ram': 96 * KB, 'flash': 640 * KB},
    'oven': None,
}

# Name in the report, and name of the memory region in the map file
REGIONS = {'ram': 'RAM', 'flash': 'FLASH'}

STACKS = 'Stacks'
STRINGS = 'Rest: texts of all parts, merged by the linker'
GAPS = 'Rest: gaps'

# The first rule that matches decides. Each one is compared with
# "<library>(<object file>):<section>". All paths are relative to the build folder,
# only the libraries of the toolchain have absolute ones.
RULES = [
    ('LVGL: widget memory', r'modules/lvgl/.*:\.bss\.lvgl_heap_mem$'),
    ('LVGL: draw buffers', r'modules/lvgl/.*\(lvgl\.c\.obj\):.*\.buf\d+_\d+$'),
    ('LVGL: fonts', r'modules/lvgl/.*\(lv_font_(?!fmt_txt).*\)'),
    ('LVGL: everything else', r'modules/lvgl/'),
    ('State of app {}', r'.*:\.(?:bss|data)\._reins_app_state_(\w+)$'),
    ('Reins: icons', r'modules/bridle/subsys/reins/icons/'),
    ('Reins: launcher', r'modules/bridle/subsys/reins/apps/launcher/'),
    ('Reins: page pool', r'modules/bridle/subsys/reins/.*\(reins_page_pool\.c\.obj\):\.bss\.pool$'),
    ('Reins: everything else', r'modules/bridle/subsys/reins/'),
    ('Application', r'app/'),
    ('Zephyr', r'zephyr/'),
    ('Rest: other modules and toolchain', r''),
]
RULES = [(part, re.compile(rule)) for part, rule in RULES]

# Every sample has these parts. If one is missing, a rule does not fit any more.
EXPECTED = ('LVGL: widget memory', 'LVGL: draw buffers', 'Reins: page pool', STACKS)

# The order of the parts in the report
ORDER = [part for part, _ in RULES[:-1]] + [STACKS, RULES[-1][0], STRINGS, GAPS]


class ReportError(Exception):
    """Something that the user has to know, without a traceback"""


@dataclass(frozen=True)
class Section:
    """An output section of the linker, or a piece of one from an object file"""

    name: str
    address: int
    size: int
    load_address: int | None = None
    origin: str = ''


def parse_map(text):
    """Return the memory regions, and the output sections with their pieces."""
    head, found, body = text.partition('\nLinker script and memory map\n')
    if not found:
        raise ReportError('This is not a map file of the GNU linker')

    regions = {}
    for name, start, size in re.findall(r'^(\S+) +0x(\w+) +0x(\w+)', head, re.M):
        regions[name] = (int(start, 16), int(size, 16))

    # A long name has a line of its own, the values follow in the next one.
    body = re.sub(r'^( ?[^\s*(]\S*)\n +(?=0x\w+ +0x\w+)', r'\1 ', body, flags=re.M)

    outputs = []
    line = re.compile(
        r'^( ?)([^\s*(]\S*) +0x(\w+) +0x(\w+)(?: load address 0x(\w+)| (\S.*?))?\s*$', re.M
    )
    for match in line.finditer(body):
        piece, name, address, size, load, origin = match.groups()
        section = Section(
            name, int(address, 16), int(size, 16), int(load, 16) if load else None, origin or ''
        )
        if not piece:
            outputs.append((section, []))
        elif outputs and origin:
            outputs[-1][1].append(section)

    return regions, outputs


def read_stacks(elf_path):
    """Return the name, address and size of each stack."""
    with open(elf_path, 'rb') as file:
        elf = ELFFile(file)
        noinit = elf.get_section_by_name('noinit')
        symbols = elf.get_section_by_name('.symtab')
        if noinit is None or symbols is None:
            return []

        start = noinit['sh_addr']
        end = start + noinit['sh_size']
        return sorted(
            {
                (symbol.name, symbol['st_value'], symbol['st_size'])
                for symbol in symbols.iter_symbols()
                if symbol['st_info']['type'] == 'STT_OBJECT'
                and 'stack' in symbol.name
                and start <= symbol['st_value'] < end
            }
        )


def find_part(piece):
    name = f'{piece.origin}:{piece.name}'
    for part, rule in RULES:
        match = rule.match(name)
        if match:
            return part.format(*match.groups())

    raise AssertionError('The last rule matches everything')


def is_strings(piece):
    return re.search(r'\.str\d+\.\d+$', piece.name) is not None


def measure_region(region, outputs, stacks):
    """Return how many bytes of a region each part needs."""
    origin, length = region
    owners = [None] * length
    end = origin
    parts = Counter()

    def paint(start, size, part, over):
        first = start - origin
        for i in range(first, first + size):
            if owners[i] not in over:
                raise ReportError(f'{part} and {owners[i]} both use address {origin + i:#x}')
            owners[i] = part

    for output, pieces in outputs:
        if output.name == 'tbss':
            # Only the size of variables that each thread has on its stack
            continue

        # In the region at runtime, and the initial values of variables in flash
        for address in (output.address, output.load_address):
            if address is None or not origin <= address < origin + length or output.size == 0:
                continue

            end = max(end, address + output.size)
            offset = address - output.address

            # The linker merges equal texts. The map shows all of them at the first
            # piece, and the others with their old size at an address that something
            # else uses. So the texts come first, and the rest replaces them.
            for piece in sorted(pieces, key=is_strings, reverse=True):
                size = min(piece.size, output.address + output.size - piece.address)
                if size <= 0:
                    # The app needs no state, this is worth a line as well.
                    parts[find_part(piece)] += 0
                elif is_strings(piece):
                    paint(piece.address + offset, size, STRINGS, (None, STRINGS))
                else:
                    paint(piece.address + offset, size, find_part(piece), (None, STRINGS))

    for _, address, size in stacks:
        if origin <= address < origin + length:
            for i in range(address - origin, address - origin + size):
                owners[i] = STACKS

    parts.update(owner or GAPS for owner in owners[: end - origin])
    return parts


def measure(build_dir):
    """Return the memory that a finished build needs."""
    zephyr = Path(build_dir) / 'zephyr'
    try:
        regions, outputs = parse_map((zephyr / 'zephyr.map').read_text(errors='replace'))
        stacks = read_stacks(zephyr / 'zephyr.elf')
    except FileNotFoundError as e:
        raise ReportError(f'{e.filename} does not exist, build the application first') from e

    parts = {}
    total = {}
    for key, name in REGIONS.items():
        if name not in regions:
            raise ReportError(f'{build_dir}: there is no memory region {name}')
        used = measure_region(regions[name], outputs, stacks)
        total[key] = used.total()
        for part, size in used.items():
            parts.setdefault(part, dict.fromkeys(REGIONS, 0))[key] = size

    return {'total': total, 'parts': parts, 'stacks': {name: size for name, _, size in stacks}}


def linker_total(output):
    """Return the total that the linker itself has printed."""
    total = {}
    for key, name in REGIONS.items():
        match = re.search(rf'^ *{name}: +(\d+) (B|KB|MB) ', output, re.M)
        if not match:
            raise ReportError(f'The linker has not told how much of {name} it uses')
        total[key] = int(match[1]) * {'B': 1, 'KB': KB, 'MB': KB * KB}[match[2]]

    return total


def build(source, shield, build_dir):
    """Build a sample, and return the memory that it needs."""
    print(f'Building {source} for {shield}', file=sys.stderr, flush=True)
    command = ['west', 'build', '--pristine', 'always', '--no-sysbuild', '--board', BOARD]
    command += ['--shield', shield, '--build-dir', str(build_dir), str(source)]
    result = subprocess.run(
        command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False
    )
    if result.returncode != 0:
        print(result.stdout, file=sys.stderr)
        raise ReportError(f'{source} does not build for {shield}')

    memory = measure(build_dir)
    expected = linker_total(result.stdout)
    if memory['total'] != expected:
        raise ReportError(
            f'{build_dir}: the report has {memory["total"]}, but the linker {expected}'
        )
    missing = [part for part in EXPECTED if part not in memory['parts']]
    if missing:
        raise ReportError(
            f'{build_dir}: found nothing for {", ".join(missing)}, please correct the rules'
        )

    return memory


def build_samples(bridle, out_dir, skip_missing):
    """Build all samples for all displays."""
    builds = {}
    for sample in SAMPLES:
        source = bridle / 'samples/reins' / sample
        if not source.is_dir():
            if not skip_missing:
                raise ReportError(f'{source} does not exist')
            print(f'{source} does not exist, skipped', file=sys.stderr)
            continue
        for shield in SHIELDS:
            name = f'{sample}, {shield}'
            build_dir = out_dir / f'{Path(sample).name}-{shield}'
            builds[name] = build(source, shield, build_dir)

    return builds


def limits_of(name):
    return SAMPLES.get(name.partition(', ')[0]) or {}


def find_violations(builds):
    return [
        f'{name}: {memory["total"][key]} B of {region}, the limit is {limit} B'
        for name, memory in builds.items()
        for key, region in REGIONS.items()
        if (limit := limits_of(name).get(key)) is not None and memory['total'][key] > limit
    ]


def position(part):
    """Sort the parts in the order of the rules, and the apps by name."""
    known = ORDER.index('State of app {}') if part.startswith('State of app ') else None
    return (ORDER.index(part) if known is None else known, part)


def with_change(size, base):
    """A size, and how it differs from the base if there is one"""
    if base is None:
        return f'{size}'
    return f'{size} ({size - base:+})' if size != base else f'{size} (=)'


def table(header, rows):
    lines = [header, ['---'] + ['---:'] * (len(header) - 1), *rows]
    return '\n'.join('| ' + ' | '.join(line) + ' |' for line in lines)


def render(builds, base=None):
    """Return the report as Markdown. The base is a report to compare with."""
    out = ['# Memory of Reins', '']
    if base:
        out += ['In bytes, with the change to the base in parentheses.', '']
    elif base is not None:
        out += ['In bytes. There are no figures of the base to compare with.', '']
    else:
        out += ['In bytes.', '']
    base = base or {}

    rows = []
    for name, memory in builds.items():
        old = base.get(name, {}).get('total', {})
        row = [name]
        for key in REGIONS:
            limit = limits_of(name).get(key)
            row += [with_change(memory['total'][key], old.get(key)), str(limit or '-')]
        rows.append(row)
    out += [table(['Build', 'RAM', 'Limit', 'Flash', 'Limit'], rows), '']

    for violation in find_violations(builds):
        out += [f'**Too much memory:** {violation}', '']

    for name, memory in builds.items():
        old = base.get(name)
        old_parts = old['parts'] if old else {}
        rows = []
        for part in sorted(memory['parts'].keys() | old_parts.keys(), key=position):
            size = memory['parts'].get(part, dict.fromkeys(REGIONS, 0))
            old_size = old_parts.get(part, dict.fromkeys(REGIONS, 0)) if old else {}
            rows.append([part] + [with_change(size[key], old_size.get(key)) for key in REGIONS])
        total = [
            with_change(memory['total'][key], old['total'][key] if old else None) for key in REGIONS
        ]
        rows.append(['**Total**', *total])
        stacks = ', '.join(f'`{stack}` {size}' for stack, size in memory['stacks'].items())
        out += [f'## {name}', '', table(['Part', 'RAM', 'Flash'], rows), '']
        out += [f'Stacks: {stacks}', '']

    return '\n'.join(out)


def load_base(path):
    """Return the builds in a file from --save, or nothing if there is no such file."""
    try:
        return json.loads(path.read_text())
    except FileNotFoundError:
        return {}
    except ValueError as e:
        raise ReportError(f'{path} is not a file from --save: {e}') from e


def parse_args(argv):
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
        allow_abbrev=False,
    )
    parser.add_argument(
        'build_dir',
        nargs='*',
        type=Path,
        help='folder of a finished build to report on, instead of building the samples',
    )
    parser.add_argument('--save', type=Path, metavar='FILE', help='save the figures as JSON')
    parser.add_argument(
        '--base',
        type=Path,
        metavar='FILE',
        help='compare with figures from --save, a file that does not exist is not an error',
    )
    parser.add_argument(
        '--out-dir',
        type=Path,
        default=Path('build-reins-memory'),
        metavar='DIR',
        help='where to build the samples (default: %(default)s)',
    )
    parser.add_argument(
        '--bridle',
        type=Path,
        default=Path(__file__).resolve().parents[2],
        metavar='DIR',
        help='take the samples from this checkout (default: the one of this script)',
    )
    parser.add_argument(
        '--skip-missing',
        action='store_true',
        help='leave out samples that do not exist, for a checkout that is older than Reins',
    )
    return parser.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    try:
        base = load_base(args.base) if args.base else None
        if args.build_dir:
            builds = {str(path): measure(path) for path in args.build_dir}
        else:
            builds = build_samples(args.bridle, args.out_dir, args.skip_missing)
    except ReportError as e:
        sys.exit(f'error: {e}')

    if args.save:
        args.save.parent.mkdir(parents=True, exist_ok=True)
        args.save.write_text(json.dumps(builds, indent=2) + '\n')

    print(render(builds, base))

    violations = find_violations(builds)
    if violations:
        sys.exit('\n'.join(f'error: {violation}' for violation in violations))


if __name__ == '__main__':
    main()
