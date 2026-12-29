#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Create the Montserrat fonts of Reins with German letters.

The fonts are the ones of LVGL with more characters. So this uses the same sources as
LVGL, which are in the LVGL module of the workspace, the same symbols and the same
options. The files are checked in, so a build does not need this script.

It needs lv_font_conv in exactly the version below, which needs Node.js:
https://github.com/lvgl/lv_font_conv
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CONVERTER_VERSION = '1.5.2'
SIZES = (14, 18, 28)

# The files of LVGL, with their SHA-256, so that a new LVGL does not change the fonts
# without notice.
TEXT_FONT = 'Montserrat-Medium.ttf'
SYMBOL_FONT = 'FontAwesome5-Solid+Brands+Regular.woff'
CHECKSUMS = {
    TEXT_FONT: '421f26b23e2be6b98373d32acd3cb2897b154d4bf0a77d26534ce476e4cbed53',
    SYMBOL_FONT: 'f4e42f6cd69e5dbdcccc0f2f5be136cebde0e427641e45403bf9173a92da95f4',
}

# As LVGL: ASCII, the degree sign and the bullet
LVGL_RANGE = '0x20-0x7F,0xB0,0x2022'
# German letters, the euro sign, German quotation marks and the dash
GERMAN = 'ÄÖÜäöüß€„“–'

BRIDLE = Path(__file__).resolve().parents[2]
FONT_DIR = BRIDLE / 'subsys/reins/backends/lvgl/fonts'

HEADER = """/*
 * SPDX-FileCopyrightText: 2011 The Montserrat Project Authors
 * SPDX-FileCopyrightText: 2022 Fonticons, Inc.
 * SPDX-License-Identifier: OFL-1.1
 */

/*
 * Created by scripts/fonts/reins_fonts.py, do not edit.
 *
 * Montserrat Medium, {size} pixels, 4 bits per pixel, with the symbols of LVGL from
 * Font Awesome 5 Free.
 * Characters: {range} and {characters}
 */

/* clang-format off */

#include <lvgl.h>
"""


def lvgl_path(argument):
    if argument:
        return Path(argument)
    zephyr = Path(os.environ.get('ZEPHYR_BASE', BRIDLE.parent / 'zephyr'))
    return zephyr.parent / 'modules/lib/gui/lvgl'


def check_sources(fonts):
    for name, expected in CHECKSUMS.items():
        found = hashlib.sha256((fonts / name).read_bytes()).hexdigest()
        if found != expected:
            sys.exit(f'{fonts / name}: SHA-256 is {found}, not {expected}')


def find_converter(argument):
    converter = argument or shutil.which('lv_font_conv')
    if not converter:
        sys.exit(f'lv_font_conv {CONVERTER_VERSION} is not in PATH, see --lv-font-conv')
    command = [converter]
    if converter.endswith('.js'):
        command = ['node', converter]
    version = subprocess.run(
        [*command, '--version'], check=True, capture_output=True, text=True
    ).stdout.strip()
    if version != CONVERTER_VERSION:
        sys.exit(f'{converter} has version {version}, not {CONVERTER_VERSION}')
    return command


def symbols(fonts):
    """The code points of the symbols that LVGL puts into its fonts."""
    generator = (fonts / 'built_in_font_gen.py').read_text()
    return re.search(r'^syms = "([0-9,]+)"', generator, re.MULTILINE).group(1)


def of_lvgl(lvgl, size, member):
    """A value of the font of LVGL that this version of the converter does not write."""
    source = (lvgl / f'src/font/lv_font_montserrat_{size}.c').read_text()
    return re.search(rf'\.{member} = (\d+)', source).group(1)


def zephyr_style(body):
    """Give the output of the converter the form that the checks of Zephyr accept."""
    # An opening brace at the end of the line, and the end of a comment on its own line
    body = body.replace(' =\n{', ' = {')
    body = re.sub(r'^( \*-+)\*/$', r'\1\n */', body, flags=re.MULTILINE)
    # Shorter lines
    body = re.sub(
        r'^( +)(\{.*\}) /\* id = 0 reserved \*/,',
        r'\1/* id = 0 reserved */\n\1\2,',
        body,
        flags=re.MULTILINE,
    )
    body = re.sub(r', (?=\.(?:glyph_id_ofs_list|list_length) =)', ',\n        ', body)
    body = re.sub(r' +/\*The custom font data\..*\*/', ' /*The custom font data*/', body)
    body = body.replace('.ofs_y = 0},  /*', '.ofs_y = 0}, /*')
    body = body.replace(
        ',    /*Function pointer to get glyph\'s', ', /*Function pointer to get glyph\'s'
    )
    # Tabs for the indentation
    return re.sub(
        r'^(?:    )+',
        lambda match: '\t' * (len(match.group(0)) // 4),
        body,
        flags=re.MULTILINE,
    )


def create(command, lvgl, size, name, characters):
    fonts = lvgl / 'scripts/generators/built_in_font'
    codes = ','.join(f'0x{ord(character):X}' for character in characters)
    with tempfile.TemporaryDirectory() as folder:
        output = Path(folder) / f'{name}.c'
        subprocess.run(
            [
                *command,
                '--no-compress',
                '--no-prefilter',
                '--bpp=4',
                f'--size={size}',
                f'--font={fonts / TEXT_FONT}',
                f'--range={LVGL_RANGE},{codes}',
                f'--font={fonts / SYMBOL_FONT}',
                f'--range={symbols(fonts)}',
                '--format=lvgl',
                '--force-fast-kern-format',
                f'--output={output}',
            ],
            check=True,
        )
        text = output.read_text()

    # Replace the header, which has paths of this PC, and the switch of LVGL.
    guard = name.upper()
    start = text.index('/*-----------------\n *    BITMAPS')
    end = text.index(f'#endif /*#if {guard}*/')
    body = text[start:end].rstrip() + '\n'

    # The same values as LVGL, so that a label has the same size with both fonts.
    body, count = re.subn(
        r'^(\s*\.base_line = \d+,.*\n)',
        lambda match: (
            match.group(1)
            + '#if LV_VERSION_CHECK(9, 6, 0) || LVGL_VERSION_MAJOR >= 10\n'
            + f'    .cap_height = {of_lvgl(lvgl, size, "cap_height")},\n'
            + f'    .x_height = {of_lvgl(lvgl, size, "x_height")},\n'
            + '#endif\n'
            + '#if LV_VERSION_CHECK(9, 3, 0) || LVGL_VERSION_MAJOR >= 10\n'
            + '    .static_bitmap = 1,\n'
            + '#endif\n'
        ),
        body,
        flags=re.MULTILINE,
    )
    if count != 1:
        sys.exit(f'{name}: the output of the converter has an unknown form')

    # The converter knows only LVGL 8, so make the fonts constant data for every later LVGL.
    # Only LVGL 8 has a cache for the glyphs.
    body = body.replace('#if LV_VERSION_CHECK(8, 0, 0)', '#if LVGL_VERSION_MAJOR >= 8')
    body = re.sub(
        r'#if LVGL_VERSION_MAJOR >= 8'
        r'(?=\n(?:/\*.*\n)?(?:static  lv_font_fmt_txt_glyph_cache_t| +\.cache))',
        '#if LVGL_VERSION_MAJOR == 8',
        body,
    )

    body, count = re.subn(
        r'(static  lv_font_fmt_txt_glyph_cache_t cache;\n)(static const lv_font_fmt_txt_dsc_t)',
        r'\1#endif\n\n#if LVGL_VERSION_MAJOR >= 8\n\2',
        body,
    )
    if count != 1:
        sys.exit(f'{name}: the output of the converter has an unknown form')

    body = zephyr_style(body)

    # The names of the characters in the comments can have any character.
    header = HEADER.format(size=size, range=LVGL_RANGE, characters=characters)
    result = header + '\n' + body
    return ''.join(line.rstrip() + '\n' for line in result.splitlines())


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--lv-font-conv', help='lv_font_conv, or its file lv_font_conv.js')
    parser.add_argument('--lvgl', help='folder of the LVGL module')
    parser.add_argument('--output', type=Path, default=FONT_DIR, help='folder for the files')
    parser.add_argument(
        '--name',
        default='reins_lvgl_montserrat',
        help='start of the names of the fonts, the size follows',
    )
    parser.add_argument(
        '--characters',
        default=GERMAN,
        help='characters in addition to those of the fonts of LVGL (default: %(default)s)',
    )
    parser.add_argument(
        '--check', action='store_true', help='only compare with the files, do not write them'
    )
    args = parser.parse_args()

    lvgl = lvgl_path(args.lvgl)
    check_sources(lvgl / 'scripts/generators/built_in_font')
    command = find_converter(args.lv_font_conv)

    different = []
    for size in SIZES:
        name = f'{args.name}_{size}'
        content = create(command, lvgl, size, name, args.characters)
        path = args.output / f'{name}.c'
        if not args.check:
            path.write_text(content)
        elif not path.is_file() or path.read_text() != content:
            different.append(str(path))

    if different:
        sys.exit('These files differ: ' + ', '.join(different))


if __name__ == '__main__':
    main()
