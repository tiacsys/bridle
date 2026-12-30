# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests of the script that makes icons from SVG files.

Run them with: python3 -m pytest scripts/reins/tests
"""

import io
import sys
import urllib.error
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import icons  # noqa: E402

# The left half is red, and the right half is empty.
HALF = (
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 2 2">'
    '<path fill="#f00" d="M0 0h1v2H0z"/></svg>'
)


def lvgl():
    """Return the folder of LVGL next to Bridle, as west puts it."""
    for name in ('resvg_py', 'png', 'lz4'):
        pytest.importorskip(name)
    folder = Path(__file__).resolve().parents[4] / 'modules/lib/gui/lvgl'
    if not (folder / 'scripts/LVGLImage.py').exists():
        pytest.skip('LVGL is not in the workspace')
    return folder


@pytest.fixture(name='half')
def fixture_half(tmp_path):
    """Write the SVG file."""
    path = tmp_path / 'half.svg'
    path.write_text(HALF, encoding='utf-8')
    return path


def build(tmp_path, lines, *options):
    """Run the command as the build does. Return the exit code, the C file and the header."""
    (tmp_path / 'icons.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    source, header = tmp_path / 'icons.c', tmp_path / 'icons.h'
    code = icons.main(
        [
            'build',
            f'--list={tmp_path / "icons.txt"}',
            f'--source={source}',
            f'--header={header}',
            *options,
        ]
    )
    texts = [path.read_text(encoding='utf-8') if path.exists() else '' for path in (source, header)]
    return code, *texts


def test_sizes_of_all_callers_are_together():
    """An icon that two modules use is in the image once, with the sizes of both."""
    found = icons.read_list('icon_b|small|/b.svg\nsymbol_a|small|/a.svg\nicon_b|small,large|/b.svg')
    assert [icon.name for icon in found] == ['icon_b', 'symbol_a']
    assert found[0].sizes == {'small', 'large'}


def test_two_files_with_one_name(tmp_path, capsys):
    """Two different pictures cannot have the same name in C."""
    code, *_ = build(tmp_path, ['icon_lamp|small|/one/lamp.svg', 'icon_lamp|small|/two/lamp.svg'])
    assert code == 1
    error = capsys.readouterr().err
    assert '/one/lamp.svg' in error and '/two/lamp.svg' in error


def test_symbol_is_only_a_shape(half):
    """The color of the file does not matter, each pixel has one byte."""
    image = icons.convert(lvgl(), icons.render(half, 2), 'A8', 1)
    assert image == (2, 2, 2, bytes([255, 0, 255, 0]))


def test_icon_keeps_its_colors(half):
    """Red has 16 bits, and the shape comes after all colors."""
    width, height, stride, data = icons.convert(lvgl(), icons.render(half, 2), 'RGB565A8', 1)
    assert (width, height, stride) == (2, 2, 4)
    assert data[0:2] == b'\x00\xf8'
    assert data[8:] == bytes([255, 0, 255, 0])


def test_lines_are_aligned(half):
    """A display controller can need lines with a certain length."""
    assert icons.convert(lvgl(), icons.render(half, 2), 'A8', 4)[2] == 4


def test_c_files(tmp_path, half):
    """The C file has the sizes that are needed, and the header declares each icon."""
    lines = [f'symbol_half|small|{half}', f'icon_half|small,large|{half}']
    code, source, header = build(tmp_path, lines, f'--lvgl={lvgl()}', '--small=4', '--large=6')
    assert code == 0
    assert 'extern const struct reins_icon icon_half;' in header
    assert '.header.w = 6,' in source and '.header.w = 4,' in source
    assert 'symbol_half_small' in source and 'symbol_half_large' not in source
    assert source.count('.symbol = true,') == 1


def test_no_pictures_without_lvgl(tmp_path):
    """Another backend needs no picture, and no Python package."""
    code, source, _ = build(tmp_path, ['icon_lamp|small|/missing/lamp.svg'])
    assert code == 0
    assert 'const struct reins_icon icon_lamp = {' in source
    assert 'lvgl' not in source


def test_empty_list(tmp_path):
    """An app without icons still builds."""
    code, _, header = build(tmp_path, [])
    assert code == 0
    assert 'extern' not in header


def test_header_keeps_its_date(tmp_path):
    """The same icons must not build the whole app again."""
    build(tmp_path, ['icon_lamp|small|/lamp.svg'])
    before = (tmp_path / 'icons.h').stat().st_mtime_ns
    build(tmp_path, ['icon_lamp|small,large|/lamp.svg'])
    assert (tmp_path / 'icons.h').stat().st_mtime_ns == before


def test_broken_svg(tmp_path, capsys):
    """The message names the file."""
    folder = lvgl()
    path = tmp_path / 'broken.svg'
    path.write_text('<svg', encoding='utf-8')
    code, *_ = build(tmp_path, [f'icon_broken|small|{path}'], f'--lvgl={folder}')
    assert code == 1
    assert 'broken.svg' in capsys.readouterr().err


def test_fetch(tmp_path, monkeypatch):
    """The name of a Fluent icon is a part of two folders."""
    asked = []

    def urlopen(url, timeout):
        asked.append((url, timeout))
        return io.BytesIO(HALF.encode())

    monkeypatch.setattr(icons.urllib.request, 'urlopen', urlopen)
    assert icons.main(['fetch', 'fluent', 'clock_alarm', '-o', str(tmp_path)]) == 0
    assert asked[0][0].endswith('assets/Clock%20Alarm/SVG/ic_fluent_clock_alarm_24_color.svg')
    assert (tmp_path / 'clock_alarm.svg').read_text(encoding='utf-8') == HALF + '\n'


def test_fetch_unknown(tmp_path, monkeypatch, capsys):
    """A name that the library does not have leads to a message, not to a file."""

    def urlopen(url, timeout):
        raise urllib.error.HTTPError(url, 404, 'Not Found', None, None)

    monkeypatch.setattr(icons.urllib.request, 'urlopen', urlopen)
    assert icons.main(['fetch', 'material', 'nothing', '-o', str(tmp_path)]) == 1
    assert 'material has no icon "nothing"' in capsys.readouterr().err
    assert icons.main(['fetch', 'material', '../x', '-o', str(tmp_path)]) == 1
    assert not list(tmp_path.iterdir())


def test_wide_drawing_is_in_the_middle(tmp_path):
    """Every icon is a square, so that all rows and tiles have the same height."""
    lvgl()
    path = tmp_path / 'wide.svg'
    path.write_text(
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 4 2">'
        '<path fill="#f00" d="M0 0h4v2H0z"/></svg>',
        encoding='utf-8',
    )

    _, _, _, data = icons.convert(lvgl(), icons.render(path, 4), 'A8', 1)

    assert data == bytes(4) + b'\xff' * 8 + bytes(4)
