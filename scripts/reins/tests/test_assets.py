# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests of the script that makes the pictures of pages.

Run them with: python3 -m pytest scripts/reins/tests
"""

import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import assets  # noqa: E402

Image = pytest.importorskip('PIL.Image')

RED, BLUE = (255, 0, 0), (0, 0, 255)


def lvgl():
    """Return the folder of LVGL next to Bridle, as west puts it."""
    for name in ('resvg_py', 'png', 'lz4'):
        pytest.importorskip(name)
    folder = Path(__file__).resolve().parents[4] / 'modules/lib/gui/lvgl'
    if not (folder / 'scripts/LVGLImage.py').exists():
        pytest.skip('LVGL is not in the workspace')
    return folder


def halves(path, size=(80, 40), mode='RGB'):
    """Write a picture with a red left half and a blue right half."""
    picture = Image.new(mode, size, RED)
    picture.paste(BLUE, (size[0] // 2, 0, *size))
    picture.save(path)
    return path


def build(tmp_path, lines, *options):
    """Run the command as the build does. Return the exit code, the C file and the header."""
    (tmp_path / 'assets.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    source, header = tmp_path / 'assets.c', tmp_path / 'assets.h'
    code = assets.main(
        [
            *('build', '--list', str(tmp_path / 'assets.txt')),
            *('--source', str(source), '--header', str(header), *options),
        ]
    )
    return code, *(p.read_text(encoding='utf-8') if p.exists() else '' for p in (source, header))


@pytest.mark.parametrize('name', ['halves.png', 'halves.jpg'])
def test_picture_fills_its_size(tmp_path, name):
    """A picture with another shape loses its edges, but nothing gets out of shape."""
    picture = assets.load(halves(tmp_path / name), (20, 20))

    assert picture.size == (20, 20)
    left, right = picture.getpixel((2, 10)), picture.getpixel((17, 10))
    assert left[0] > 240 and left[2] < 20
    assert right[0] < 20 and right[2] > 240


def test_svg_is_sharp_in_each_size(tmp_path):
    """An SVG file is drawn in the size that the display needs."""
    pytest.importorskip('resvg_py')
    path = tmp_path / 'halves.svg'
    path.write_text(
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 2 1">'
        '<path fill="#f00" d="M0 0h1v1H0z"/><path fill="#00f" d="M1 0h1v1H1z"/></svg>',
        encoding='utf-8',
    )

    picture = assets.load(path, (200, 200)).convert('RGB')

    assert picture.size == (200, 200)
    assert picture.getpixel((98, 100)) == RED
    assert picture.getpixel((101, 100)) == BLUE


def test_photo_of_a_phone_is_upright(tmp_path):
    """A camera can save a photo on its side, with a note how to turn it."""
    exif = Image.Exif()
    exif[0x0112] = 6  # turn it to the right
    picture = Image.new('RGB', (40, 80), RED)
    picture.paste(BLUE, (0, 40, 40, 80))
    picture.save(tmp_path / 'photo.jpg', exif=exif)

    upright = assets.load(tmp_path / 'photo.jpg', (80, 40))

    assert upright.getpixel((5, 20))[2] > 240
    assert upright.getpixel((75, 20))[0] > 240


def test_formats(tmp_path):
    """Only a picture with empty parts needs the memory for them."""
    options = ('--lvgl', str(lvgl()))
    Image.new('RGBA', (8, 4), (*RED, 255)).save(tmp_path / 'full.png')
    Image.new('RGBA', (8, 4), (*RED, 128)).save(tmp_path / 'glass.png')

    code, source, header = build(
        tmp_path,
        [f'asset_{n}|8x4|{tmp_path / n}.png' for n in ('full', 'glass')],
        *options,
    )

    assert code == 0
    assert 'LV_COLOR_FORMAT_RGB565,' in source
    assert 'LV_COLOR_FORMAT_RGB565A8,' in source
    assert '.name = "glass"' in source
    assert 'extern const struct reins_asset asset_full;' in header


def test_without_pictures(tmp_path):
    """The pages of a product without assets still compile, and need no package."""
    code, source, _ = build(tmp_path, ['asset_a|8x4|/does/not/exist.png'])

    assert code == 0
    assert 'const struct reins_asset asset_a' in source
    assert 'lvgl.h' not in source


@pytest.mark.parametrize('name', ['broken.png', 'broken.svg'])
def test_broken_file(tmp_path, capsys, name):
    """The message names the file."""
    folder = lvgl()
    (tmp_path / name).write_text('no picture', encoding='utf-8')

    code, _, _ = build(tmp_path, [f'asset_a|8x4|{tmp_path / name}'], '--lvgl', str(folder))

    assert code == 1
    assert name in capsys.readouterr().err


def test_one_name_for_two_pictures(tmp_path, capsys):
    """Two files, or two sizes, cannot have the same name."""
    lines = ['asset_a|8x4|/x/a.png', 'asset_a|8x8|/x/a.png']

    assert build(tmp_path, lines)[0] == 1
    assert 'asset_a' in capsys.readouterr().err
    assert build(tmp_path, lines[:1] * 2)[0] == 0


def test_files(tmp_path):
    """The images are in files, and a file that is not needed any more disappears."""
    folder = tmp_path / 'files'
    folder.mkdir()
    (folder / 'old.bin').write_bytes(b'old')
    halves(tmp_path / 'a.png')

    code, source, _ = build(
        tmp_path,
        [f'asset_a|8x4|{tmp_path / "a.png"}'],
        *('--lvgl', str(lvgl()), '--files', str(folder)),
    )

    assert code == 0
    assert sorted(file.name for file in folder.iterdir()) == ['.complete', 'a.bin']
    data = (folder / 'a.bin').read_bytes()
    assert data[:12] == bytes([0x19, 0x12, 0, 0, 8, 0, 4, 0, 16, 0, 0, 0])
    assert len(data) == 12 + 8 * 4 * 2
    assert '.image' not in source
    assert 'reins_assets_sim' not in source


def test_files_for_the_simulator(tmp_path):
    """The simulator gets the same files in its image."""
    halves(tmp_path / 'a.png')

    code, source, _ = build(
        tmp_path,
        [f'asset_a|8x4|{tmp_path / "a.png"}'],
        *('--lvgl', str(lvgl()), '--files', str(tmp_path / 'files'), '--sim'),
    )

    assert code == 0
    assert '{"a", a_file, sizeof(a_file)},' in source
    assert '0x19, 0x12,' in source
