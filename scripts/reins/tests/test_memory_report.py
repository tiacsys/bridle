# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests of the memory report. They need no build and no toolchain.

Run them with: python3 -m pytest scripts/reins/tests
"""

import json
import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import memory_report  # noqa: E402

# Shortened from the map file of a real build. The regions start at 0x1000 (flash)
# and 0x8000 (RAM), to keep the numbers small.
MAP = """\
Archive member included to satisfy reference by file (symbol)

app/libapp.a(bake.c.obj)      (--whole-archive)

Memory Configuration

Name             Origin             Length             Attributes
FLASH            0x00001000         0x00001000         xr
RAM              0x00008000         0x00001000         xw
*default*        0x00000000         0xffffffff

Linker script and memory map

                0x00001000                        . = 0x1000

text            0x00001000       0x90
                0x00001000                        __text_start = .
 *(SORT_BY_ALIGNMENT(.text))
 .text.main_open
                0x00001000       0x20 app/libapp.a(bake.c.obj)
                0x00001000                main_open
 .text.lv_init  0x00001020       0x40 modules/lvgl/libmodules__lvgl.a(lv_init.c.obj)
 .text.reins_open
                0x00001060       0x10 modules/bridle/subsys/reins/libreins.a(reins_core.c.obj)
 .text.k_sleep  0x00001070        0x8 zephyr/kernel/libkernel.a(sched.c.obj)
 .text.memcpy   0x00001078        0x4 /opt/sdk/lib/libc.a(memcpy.c.o)
 *fill*         0x0000107c        0x4
 .text.draw     0x00001080       0x10 modules/bridle/subsys/reins/apps/launcher/l.a(launcher.c.obj)
 .glue_7        0x00001090        0x0 linker stubs

tbss            0x00001090        0x4
 .tbss.errno    0x00001090        0x4 zephyr/libzephyr.a(errno.c.obj)

rodata          0x00001090       0x50
 .rodata.main_open.str1.1
                0x00001090       0x20 app/libapp.a(bake.c.obj)
                                 0x28 (size before relaxing)
 .rodata.lv_init.str1.1
                0x000010b0       0x18 modules/lvgl/libmodules__lvgl.a(lv_init.c.obj)
 .rodata.glyphs
                0x000010b0       0x30 modules/lvgl/libmodules__lvgl.a(lv_font_montserrat_14.c.obj)
 .rodata.other.str1.1
                0x000010e0       0x13 zephyr/kernel/libkernel.a(sched.c.obj)

datas           0x00008000        0x8 load address 0x000010e0
 .data.speed    0x00008000        0x8 zephyr/libzephyr.a(uart.c.obj)

bss             0x00008008      0x178
 .bss._reins_app_state_bake
                0x00008008        0x8 app/libapp.a(bake.c.obj)
 .bss._reins_app_state_launcher
                0x00008010        0x0 modules/bridle/subsys/reins/apps/launcher/l.a(launcher.c.obj)
 .bss.pool      0x00008010       0x40 modules/bridle/subsys/reins/libreins.a(reins_page_pool.c.obj)
 .bss.pool      0x00008050       0x10 modules/bridle/subsys/reins/libreins.a(reins_core.c.obj)
 .bss.lvgl_heap_mem
                0x00008060      0x100 modules/lvgl/libmodules__lvgl.a(lvgl_mem.c.obj)
 .bss.buf0_0    0x00008160       0x20 modules/lvgl/libmodules__lvgl.a(lvgl.c.obj)

noinit          0x00008180       0x60
 .noinit.lvgl.c.0
                0x00008180       0x40 modules/lvgl/libmodules__lvgl.a(lvgl.c.obj)
 .noinit.log.c.1
                0x000081c0       0x20 zephyr/libzephyr.a(log_core.c.obj)

.debug_info     0x00000000     0x5000
 .debug_info    0x00000000     0x5000 app/libapp.a(bake.c.obj)
OUTPUT(zephyr/zephyr.elf elf32-littlearm)
"""

STACKS = [('lvgl_workqueue_stack', 0x8180, 0x40)]

LINKER = """\
Memory region         Used Size  Region Size  %age Used
           FLASH:         232 B         4 KB      5.66%
             RAM:         480 B         4 KB     11.72%
"""


@pytest.fixture
def build_dir(tmp_path, monkeypatch):
    """A finished build that consists of the map file above"""
    (tmp_path / 'zephyr').mkdir()
    (tmp_path / 'zephyr/zephyr.map').write_text(MAP)
    monkeypatch.setattr(memory_report, 'read_stacks', lambda path: STACKS)
    return tmp_path


@pytest.fixture
def workspace(tmp_path, monkeypatch):
    """A checkout with two samples, and a west that writes the map file above"""
    for sample in memory_report.SAMPLES:
        (tmp_path / 'bridle/samples/reins' / sample).mkdir(parents=True)
    monkeypatch.setattr(memory_report, 'read_stacks', lambda path: STACKS)
    monkeypatch.chdir(tmp_path)

    class Result:
        returncode = 0
        stdout = LINKER

    def west(command, **kwargs):
        zephyr = Path(command[command.index('--build-dir') + 1]) / 'zephyr'
        zephyr.mkdir(parents=True, exist_ok=True)
        (zephyr / 'zephyr.map').write_text(MAP)
        return Result

    monkeypatch.setattr(memory_report.subprocess, 'run', west)
    return tmp_path


def run(*args):
    memory_report.main([str(arg) for arg in args])


def ram(memory, part):
    return memory['parts'][part]['ram']


def flash(memory, part):
    return memory['parts'][part]['flash']


def test_parts_add_up_to_the_total(build_dir):
    memory = memory_report.measure(build_dir)

    assert memory['total'] == {'ram': 0x1E0, 'flash': 0xE8}
    for key, total in memory['total'].items():
        assert sum(part[key] for part in memory['parts'].values()) == total


def test_ram_is_split_into_parts(build_dir):
    memory = memory_report.measure(build_dir)

    assert ram(memory, 'LVGL: widget memory') == 0x100
    assert ram(memory, 'LVGL: draw buffers') == 0x20
    assert ram(memory, 'Reins: page pool') == 0x40
    assert ram(memory, 'Reins: everything else') == 0x10
    assert ram(memory, 'State of app bake') == 8
    # The stack belongs to LVGL, but has a part of its own. The log buffer is no stack.
    assert ram(memory, 'Stacks') == 0x40
    assert ram(memory, 'Zephyr') == 8 + 0x20
    assert memory['stacks'] == {'lvgl_workqueue_stack': 0x40}


def test_an_app_without_state_is_listed(build_dir):
    assert ram(memory_report.measure(build_dir), 'State of app launcher') == 0


def test_flash_is_split_into_parts(build_dir):
    memory = memory_report.measure(build_dir)

    assert flash(memory, 'Application') == 0x20
    assert flash(memory, 'LVGL: fonts') == 0x30
    assert flash(memory, 'LVGL: everything else') == 0x40
    assert flash(memory, 'Reins: everything else') == 0x10
    assert flash(memory, 'Reins: launcher') == 0x10
    assert flash(memory, 'Rest: other modules and toolchain') == 4
    # The code, and the initial value of a variable in RAM
    assert flash(memory, 'Zephyr') == 8 + 8


def test_merged_texts_do_not_count_for_the_first_app(build_dir):
    """The map shows all of them at the first object file, here the one of the app."""
    memory = memory_report.measure(build_dir)

    assert flash(memory, memory_report.STRINGS) == 0x20


def test_unused_bytes_are_visible(build_dir):
    assert flash(memory_report.measure(build_dir), 'Rest: gaps') == 4


def test_unknown_libraries_are_visible(build_dir):
    text = MAP.replace('zephyr/kernel/libkernel.a(sched', 'modules/new/libnew.a(sched')
    (build_dir / 'zephyr/zephyr.map').write_text(text)

    memory = memory_report.measure(build_dir)
    assert flash(memory, 'Rest: other modules and toolchain') == 4 + 8


def test_two_pieces_at_the_same_address_are_an_error(build_dir):
    """Otherwise the report would hide that it misunderstands the map file."""
    text = MAP.replace('.text.k_sleep  0x00001070', '.text.k_sleep  0x0000106c')
    (build_dir / 'zephyr/zephyr.map').write_text(text)

    with pytest.raises(memory_report.ReportError, match='both use address 0x106c'):
        memory_report.measure(build_dir)


def test_a_folder_without_a_build_is_an_error(tmp_path):
    with pytest.raises(SystemExit, match='build the application first'):
        run(tmp_path)


def test_a_file_that_is_no_map_is_an_error(build_dir):
    (build_dir / 'zephyr/zephyr.map').write_text('nothing')

    with pytest.raises(SystemExit, match='not a map file'):
        run(build_dir)


def test_report_on_a_finished_build(build_dir, capsys):
    run(build_dir)

    out = capsys.readouterr().out
    assert '| LVGL: widget memory | 256 | 0 |' in out
    assert '| **Total** | 480 | 232 |' in out
    assert '`lvgl_workqueue_stack` 64' in out


def test_all_samples_are_built_for_all_displays(workspace, capsys):
    run('--bridle', 'bridle', '--save', 'report.json')

    builds = json.loads(Path('report.json').read_text())
    assert len(builds) == len(memory_report.SAMPLES) * len(memory_report.SHIELDS)
    out = capsys.readouterr().out
    for name in builds:
        assert f'## {name}' in out


def test_a_total_that_differs_from_the_linker_is_an_error(workspace, monkeypatch):
    monkeypatch.setattr(memory_report, 'linker_total', lambda output: {'ram': 481, 'flash': 232})

    with pytest.raises(SystemExit, match='but the linker'):
        run('--bridle', 'bridle')


@pytest.mark.parametrize('name', ['lvgl_heap_mem', 'buf0_0', 'reins_page_pool'])
def test_a_rule_that_does_not_fit_any_more_is_an_error(workspace, monkeypatch, name):
    """After a new name in LVGL or Reins, the bytes would hide in "everything else"."""
    monkeypatch.setattr(sys.modules[__name__], 'MAP', MAP.replace(name, 'renamed'))

    with pytest.raises(SystemExit, match='please correct the rules'):
        run('--bridle', 'bridle')


@pytest.mark.parametrize('key', ['ram', 'flash'])
def test_too_much_memory_fails(workspace, monkeypatch, capsys, key):
    limit = {'ram': 480, 'flash': 232}
    monkeypatch.setitem(memory_report.SAMPLES, 'tutorials/second_page', limit)
    run('--bridle', 'bridle')
    assert 'Too much memory' not in capsys.readouterr().out

    limit[key] -= 1
    with pytest.raises(SystemExit, match=f'limit is {limit[key]} B'):
        run('--bridle', 'bridle')
    # The report is there nevertheless, it shows what has grown.
    out = capsys.readouterr().out
    assert out.count('Too much memory') == len(memory_report.SHIELDS)
    assert '| **Total** |' in out


def test_changes_to_the_base(workspace, capsys):
    run('--bridle', 'bridle', '--save', 'base.json')
    base = json.loads(Path('base.json').read_text())
    memory = base[f'oven, {memory_report.SHIELDS[0]}']
    memory['total']['ram'] -= 100
    memory['parts']['Zephyr']['ram'] -= 100
    memory['parts']['State of app timer'] = {'ram': 12, 'flash': 0}
    Path('base.json').write_text(json.dumps(base))
    capsys.readouterr()

    run('--bridle', 'bridle', '--base', 'base.json')
    out = capsys.readouterr().out
    assert '| **Total** | 480 (+100) | 232 (=) |' in out
    assert '| Zephyr | 40 (+100) | 16 (=) |' in out
    # An app that no longer exists
    assert '| State of app timer | 0 (-12) | 0 (=) |' in out


@pytest.mark.parametrize('content', [None, '{}'])
def test_a_base_without_reins_is_no_error(workspace, capsys, content):
    if content is not None:
        Path('base.json').write_text(content)

    run('--bridle', 'bridle', '--base', 'base.json')
    out = capsys.readouterr().out
    assert 'no figures of the base' in out
    assert '(+' not in out


def test_a_missing_sample_is_only_accepted_on_request(workspace):
    """The base may be older than Reins. A renamed sample must not escape its limit."""
    (workspace / 'bridle/samples/reins/oven').rmdir()

    with pytest.raises(SystemExit, match='oven does not exist'):
        run('--bridle', 'bridle')

    run('--bridle', 'bridle', '--skip-missing', '--save', 'report.json')
    builds = json.loads(Path('report.json').read_text())
    assert len(builds) == len(memory_report.SHIELDS)


def test_a_build_that_fails_is_an_error(workspace, monkeypatch, capsys):
    class Result:
        returncode = 1
        stdout = 'bake.c:1: error'

    monkeypatch.setattr(memory_report.subprocess, 'run', lambda *args, **kwargs: Result)

    with pytest.raises(SystemExit, match='does not build'):
        run('--bridle', 'bridle')
    assert 'bake.c:1: error' in capsys.readouterr().err
