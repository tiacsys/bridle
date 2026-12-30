# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests for the catalogue of all screens, without a build and without a device.

The folder catalogue contains what a run leaves behind. The pictures are made here.
"""

import json
import re
import shutil
import subprocess
import sys
import zlib
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import catalogue  # noqa: E402

EXAMPLE = Path(__file__).parent / 'catalogue'


def ppm(color):
    """A picture with 8 x 6 pixels in one color."""
    return b'P6\n8 6\n255\n' + bytes(color) * 48


@pytest.fixture
def run(tmp_path):
    """The output folder of Robot Framework."""
    folder = tmp_path / 'run'
    shutil.copytree(EXAMPLE, folder)
    # Step 4 looks the same as step 3.
    for step, red in enumerate((10, 20, 30, 30), 1):
        for language, blue in (('de', 1), ('en', 2)):
            (folder / f'{step}-{language}.ppm').write_bytes(ppm((red, 0, blue)))
    return folder


def make(run, output, others=()):
    """Write a catalogue of one image."""
    files = {}
    image = catalogue.read_run(run, files, 'bake', 'Bake')
    catalogue.add_pages([image], files, others)
    catalogue.write_catalogue(output, files, [image])
    return image


@pytest.fixture
def command(run, tmp_path, monkeypatch):
    """Call the script, but with a build and a run that only take a moment."""

    def start(*arguments):
        return catalogue.main(
            ['-o', f'{tmp_path}/out', '-w', f'{tmp_path}/work', '--only', 'oven', *arguments]
        )

    def run_stories(_build, _stories, folder, _only=()):
        shutil.copytree(run, folder, dirs_exist_ok=True)

    monkeypatch.setattr(catalogue.shutil, 'which', lambda name: name)
    monkeypatch.setattr(catalogue, 'build_sample', lambda *_: None)
    monkeypatch.setattr(catalogue, 'run_stories', run_stories)
    return start


def sections(page):
    """Split a page at its headings."""
    return page.split('<h2')[1:]


def test_png(run):
    """The picture has the same pixels in the new format."""
    png, size = catalogue.ppm_to_png((run / '1-en.ppm').read_bytes())
    start = png.index(b'IDAT')
    length = int.from_bytes(png[start - 4 : start], 'big')
    rows = zlib.decompress(png[start + 4 : start + 4 + length])
    assert size == (8, 6)
    assert rows == (b'\0' + bytes((10, 0, 2)) * 8) * 6

    with pytest.raises(ValueError, match='not complete'):
        catalogue.ppm_to_png(ppm((1, 2, 3))[:-1])


def test_stories(run, tmp_path):
    """Steps with the same picture share it, and the source language comes first."""
    image = make(run, tmp_path / 'out')
    page = (tmp_path / 'out/bake-de.html').read_text(encoding='utf-8')

    assert list(image['languages'].items()) == [('en', 'English'), ('de', 'Deutsch')]
    assert page.count('<img ') == 3
    sentences = re.findall(r'<li id="([^"]+)">([^<]+)</li>', page)
    assert ('story-1-step-3', 'When the cook wants to stop (on the way)') in sentences
    assert '(on the way)</li><li id="story-1-step-4">Then the oven asks</li>' in page
    assert 'lang="de" loading' in page
    assert 'alt="Page bake/main: Backen, Zieltemperatur 180 °C, 30 min, Noch 2 Minuten"' in page
    assert len(list((tmp_path / 'out/pictures').iterdir())) == 6
    for name in re.findall(r'src="([^"]+)"', page):
        assert (tmp_path / 'out' / name).exists()


def test_screens(run, tmp_path):
    """Another number is not another screen, but a dialog is one."""
    make(run, tmp_path / 'out')
    page = (tmp_path / 'out/bake-screens.html').read_text(encoding='utf-8')
    main, dialog, unseen = sections(page)

    assert '1. Page bake/main<' in main
    assert '2. Page bake/main with a question<' in dialog
    # Two texts are the same in English, and German tells which one it is.
    assert '<code>bake_title</code></td><td>Bake</td><td lang="de">Backen</td>' in main
    assert 'alarm_title' not in main
    assert '<code>bake_target</code></td><td>Target 180 °C</td>' in main
    assert '<td>–</td><td>30 min</td>' in main
    assert '<td class=same lang="de">Stop baking?</td>' in dialog
    link = '<a href="bake-en.html#story-1-step-3">'
    assert f'{link}The Cook Stops Baking, When the cook wants to stop (on the way)</a>' in dialog
    # A text with a number has more than one form.
    assert '<code>bake_left</code></td><td>2 minutes left</td>' in main
    assert 'bake_left' not in unseen
    assert '<td>One bread is done\n%d breads are done</td>' in unseen
    # HTML in a text must not become a part of the page.
    assert 'Broken &lt;sensor&gt;' in unseen
    assert 'alarm_title' in unseen


def test_findings(run, tmp_path):
    """A finding is below each picture that shows it, also with another number."""
    make(run, tmp_path / 'out')
    found = 'class="finding">“Zieltemperatur 180 °C” is too long'

    assert (tmp_path / 'out/bake-de.html').read_text(encoding='utf-8').count(found) == 2
    english = (tmp_path / 'out/bake-en.html').read_text(encoding='utf-8')
    assert english.count('class="finding"') == 1
    assert '“Stop baking?” is cut off' in english
    # The finding has the id of the button around a text.
    finding = {'page': 'a/b', 'dialog': None, 'language': 'en', 'id': 'stop', 'text': 'Stop'}
    screen = {'page': 'a/b', 'dialog': None, 'elements': [{'id': 'stop'}, {'text': 'Stop'}]}
    assert catalogue.is_on(finding, 'en', screen)
    screen['elements'][1]['id'] = 'other'
    assert not catalogue.is_on(finding, 'en', screen)
    # No picture shows the last one, so it is only on the start page.
    index = (tmp_path / 'out/index.html').read_text(encoding='utf-8')
    assert 'Texts that do not fit: 3' in index
    assert '“Backzeit” is covered' in index


@pytest.mark.parametrize(
    ('line', 'message', 'shown'),
    [
        ('{"page": "bake/main", "language": "de"}', 'fit.jsonl, line 1: no problem, text', 0),
        ('{"page": "ba', 'fit.jsonl, line 1: this is not JSON', 0),
        (None, 'fit.jsonl, line 1: unknown problem "ugly"', 2),
    ],
)
def test_wrong_findings(run, tmp_path, line, message, shown):
    """The pictures stay, but nobody may think that everything fits."""
    path = run / catalogue.FINDINGS
    if line is None:
        first = json.loads(path.read_text(encoding='utf-8').splitlines()[0])
        # A key that we do not know does no harm.
        line = json.dumps({**first, 'problem': 'ugly', 'color': 'red'})
    path.write_text(line, encoding='utf-8')
    image = make(run, tmp_path / 'out')

    assert image['problems'] == [message]
    assert 'unknown' in message or not image['findings']
    page = (tmp_path / 'out/bake-de.html').read_text(encoding='utf-8')
    assert page.count('<img ') == 3
    assert page.count('has the problem &quot;ugly&quot;') == shown


def test_effects(run, tmp_path):
    """The dialogs of another run are below the plain ones, and nothing else."""
    plain = tmp_path / 'plain'
    image = make(run, plain)
    for path in run.glob('*.ppm'):
        path.write_bytes(ppm((99, 99, 99)))
    effects = tmp_path / 'effects'
    make(run, effects)

    files = {}
    others = catalogue.copy_effects(effects, files)
    assert len(files) == 1
    catalogue.add_pages([image], files, others)
    for name, content in files.items():
        (plain / name).write_bytes(content)
    page = (plain / 'bake-screens.html').read_text(encoding='utf-8')
    main, dialog, _ = sections(page)
    assert 'with effects' not in main
    assert dialog.count(', plain<') == 2
    assert dialog.count(', with effects<') == 2
    for name in re.findall(r'src="([^"]+)"', page):
        assert (plain / name).exists()


def test_problems(run, tmp_path):
    """A story that fails is on the start page."""
    with (run / catalogue.STEPS).open('a', encoding='utf-8') as file:
        failed = {'kind': 'end', 'story': 'The Cook Waits', 'passed': False, 'message': 'Too late'}
        file.write(json.dumps(failed) + '\n')
    image = make(run, tmp_path / 'out')

    assert image['problems'] == ['The Cook Waits: Too late']
    assert 'Too late' in (tmp_path / 'out/index.html').read_text(encoding='utf-8')


def test_no_picture(tmp_path, command, monkeypatch):
    """If the device does not start, the start page says so."""

    def fail(_build, _stories, folder, _only):
        folder.mkdir(parents=True)
        records = [
            {'kind': 'story', 'story': 'The Cook Waits', 'suite': 'Baking', 'about': ''},
            {'kind': 'end', 'story': 'The Cook Waits', 'passed': False, 'message': 'No device'},
        ]
        lines = [json.dumps(record) for record in records]
        (folder / catalogue.STEPS).write_text('\n'.join(lines), encoding='utf-8')

    monkeypatch.setattr(catalogue, 'run_stories', fail)
    assert command() == 1
    index = (tmp_path / 'out/index.html').read_text(encoding='utf-8')
    assert '<h2>Oven</h2>' in index
    assert 'There is no picture' in index
    assert 'The Cook Waits: No device' in index
    assert index.count('href=') == 0


@pytest.mark.parametrize(
    'rest', ['', '{"kind": "st', '{"kind": "story", "story": "Next", "suite": "", "about": ""}']
)
def test_story_without_an_end(run, tmp_path, command, capsys, rest):
    """If Robot Framework is stopped, the last story is not complete."""
    path = run / catalogue.STEPS
    lines = path.read_text(encoding='utf-8').splitlines()
    assert '"end"' in lines[-1]
    path.write_text('\n'.join([*lines[:-1], rest]), encoding='utf-8')

    assert command() == 1
    assert 'The Cook Stops Baking: the story has not ended' in capsys.readouterr().err
    index = (tmp_path / 'out/index.html').read_text(encoding='utf-8')
    assert 'The Cook Stops Baking: the story has not ended' in index


def test_left_out_stories(tmp_path, command, capsys, monkeypatch):
    """With other options, some stories cannot work. Nobody may overlook that they are missing."""
    selected = []
    run_stories = catalogue.run_stories

    def remember(build, stories, folder, only):
        selected.append(only)
        run_stories(build, stories, folder)

    monkeypatch.setattr(catalogue, 'run_stories', remember)
    assert command('--only', 'gallery', '--extra-conf', 'effects.conf') == 0
    name = 'The Developer Sees All Elements Of Reins'
    assert f'Left out: Gallery, {name}' in capsys.readouterr().out
    assert name in (tmp_path / 'out/index.html').read_text(encoding='utf-8')
    assert 'The Oven Heats Up To The Target Temperature And Holds It' in selected[0]
    assert 'The Developer Answers Each Kind Of Dialog With Keys' in selected[1]
    assert name not in selected[1]

    assert command('--only', 'gallery') == 0
    assert 'Left out' not in capsys.readouterr().out
    assert selected[2:] == [[], []]

    monkeypatch.setattr(catalogue.SAMPLES['gallery'], 'without_options', ['Old Name'])
    with pytest.raises(SystemExit, match='gallery has no story "Old Name" any more'):
        command('--only', 'gallery', '--extra-conf', 'effects.conf')


def test_folder_for_the_stories(tmp_path, monkeypatch):
    """Only the folder of an earlier run may go away."""

    def robot(command, **_):
        folder = Path(command[command.index('--outputdir') + 1])
        assert list(folder.iterdir()) == []
        (folder / catalogue.STEPS).write_text('')

    monkeypatch.setattr(catalogue.subprocess, 'run', robot)
    folder = tmp_path / 'oven-stories'
    catalogue.run_stories(tmp_path, [], folder)
    catalogue.run_stories(tmp_path, [], folder)

    (folder / catalogue.STEPS).unlink()
    (folder / 'letter.txt').write_text('important')
    with pytest.raises(SystemExit, match='not from an earlier run'):
        catalogue.run_stories(tmp_path, [], folder)
    assert (folder / 'letter.txt').exists()


def test_same_folder_for_work_and_output(tmp_path, command, capsys):
    """The builds would be between the pages."""
    with pytest.raises(SystemExit):
        command('-w', f'{tmp_path}/out')
    assert '--work and --output are the same folder' in capsys.readouterr().err


def test_foreign_folder(tmp_path, command):
    """The script never writes into a folder with something else, and says so at once."""
    (tmp_path / 'out').mkdir()
    (tmp_path / 'out/letter.html').write_text('important')
    with pytest.raises(SystemExit, match='not a catalogue'):
        command()


def test_new_catalogue_replaces_the_old_one(tmp_path, command):
    """Only the files of the old catalogue go away."""
    assert command() == 0
    out = tmp_path / 'out'
    (out / 'letter.html').write_text('important')
    data = json.loads((out / catalogue.DATA).read_text(encoding='utf-8'))
    (out / 'old.html').write_text('old')
    (tmp_path / 'outside').write_text('important')
    data['files'] += ['old.html', '../outside']
    (out / catalogue.DATA).write_text(json.dumps(data), encoding='utf-8')

    assert command() == 0
    assert (out / 'letter.html').exists()
    assert (tmp_path / 'outside').exists()
    assert not (out / 'old.html').exists()


def test_failed_build(tmp_path, command, monkeypatch):
    """A build that fails says so in one line, and the old catalogue stays."""
    assert command() == 0
    old = (tmp_path / 'out' / catalogue.DATA).read_bytes()
    monkeypatch.undo()
    monkeypatch.setattr(catalogue.shutil, 'which', lambda name: name)
    failed = subprocess.CompletedProcess([], 1)
    monkeypatch.setattr(catalogue.subprocess, 'run', lambda *_, **__: failed)

    with pytest.raises(SystemExit, match='^The build of oven has failed'):
        command()
    assert (tmp_path / 'out' / catalogue.DATA).read_bytes() == old
    assert (tmp_path / 'out/index.html').exists()


def test_options_do_not_stay(tmp_path, monkeypatch):
    """The options with effects must not be in the next build without them."""
    commands = []
    done = subprocess.CompletedProcess([], 0)
    monkeypatch.setattr(catalogue.subprocess, 'run', lambda c, **_: commands.append(c) or done)
    catalogue.build_sample('gallery', tmp_path, tmp_path / 'effects.conf')
    catalogue.build_sample('gallery', tmp_path, None)

    assert f'-DEXTRA_CONF_FILE={tmp_path.resolve()}/effects.conf' in commands[0]
    assert '-DEXTRA_CONF_FILE=' in commands[1]


def test_stopped_while_writing(tmp_path, command, monkeypatch):
    """After Ctrl-C between two files, the next run cleans up."""
    write = Path.write_bytes
    written = []

    def write_three(path, content):
        if len(written) == 3:
            raise KeyboardInterrupt
        written.append(path)
        return write(path, content)

    with monkeypatch.context() as patch:
        patch.setattr(Path, 'write_bytes', write_three)
        with pytest.raises(KeyboardInterrupt):
            command()
    assert written[0].exists()
    assert not (tmp_path / 'out/index.html').exists()

    # This one is not finished, so its dialogs are of no use.
    with pytest.raises(SystemExit):
        command('-o', f'{tmp_path}/other', '--effects', f'{tmp_path}/out')
    assert command() == 0
    assert (tmp_path / 'out/index.html').exists()


def test_effects_in_the_same_folder(tmp_path, command, capsys):
    """The new catalogue would replace the one with the effects."""
    assert command() == 0
    with pytest.raises(SystemExit):
        command('--effects', f'{tmp_path}/out/../out')
    assert 'the same folder' in capsys.readouterr().err


@pytest.mark.parametrize(
    ('text', 'visible', 'fits'),
    [
        ('%d min (%s), 100 %%', '30 min (left), 100 %', True),
        ('%d min (%s), 100 %%', '30 min left, 100 %', False),
        ('%i °C', '-5 °C', True),
        ('%u apps', '3 apps', True),
        ('%3d apps', '  3 apps', True),
        ('Target %d °C', 'Target high °C', False),
    ],
)
def test_pattern(text, visible, fits):
    """The placeholders of printf() stand for a number or any text."""
    assert bool(re.fullmatch(catalogue.pattern_of(text), visible)) == fits


def test_only_placeholder():
    """A text such as "%s" would fit to everything."""
    image = {'texts': {'en': {'any': ['%s'], 'any_two': ['%s: %d'], 'stop': ['Stop']}}}
    assert catalogue.text_ids(image, {'en': 'Stop'}) == ['stop']
    assert catalogue.text_ids(image, {'en': 'Time: 3'}) == []


@pytest.mark.parametrize(
    ('form', 'visible', 'fits'),
    [
        ('Target temperature', 'Target tem...', True),
        ('%d minutes are left', '12 minutes a...', True),
        ('Target temperature', 'Timer tem...', False),
        ('Target temperature', 'Ta...', False),
        ('Wait...', 'Wait...', True),
    ],
)
def test_shortened_text(form, visible, fits):
    """A text that does not fit still has a name."""
    assert catalogue.is_form(form, visible) == fits


def test_text_with_a_number():
    """Each form leads to the name, in all languages."""
    texts = {
        'en': {'left': ['One minute', '%d minutes']},
        'de': {'left': ['Eine Minute', '%d Minuten']},
    }
    image = {'texts': texts}
    assert catalogue.text_ids(image, {'en': 'One minute', 'de': 'Eine Minute'}) == ['left']
    assert catalogue.text_ids(image, {'en': '3 minutes', 'de': '3 Minuten'}) == ['left']
    assert catalogue.text_ids(image, {'en': '3 minutes', 'de': '3 Stunden'}) == []


def test_missing_text(run, tmp_path):
    """If a language shows fewer elements, the script cannot tell which one is missing."""
    path = run / catalogue.STEPS
    records = catalogue.read_lines(path)
    records[2]['screens']['de']['elements'].pop()
    path.write_text('\n'.join(map(json.dumps, records)), encoding='utf-8')
    make(run, tmp_path / 'out')
    main = sections((tmp_path / 'out/bake-screens.html').read_text(encoding='utf-8'))[0]

    assert '<td>30 min</td><td>(not found)</td>' in main
    assert 'lang="de">Zieltemperatur 180 °C</td>' in main


def test_no_translation(run, tmp_path):
    """A language without translations looks like English, so the start page has to say it."""
    path = run / catalogue.STEPS
    records = catalogue.read_lines(path)

    def start_page(missing):
        records[1]['untranslated'] = {'en': [], 'de': missing}
        path.write_text('\n'.join(map(json.dumps, records)), encoding='utf-8')
        make(run, tmp_path / 'out')
        return (tmp_path / 'out/index.html').read_text(encoding='utf-8')

    assert 'translation' not in start_page([])
    page = start_page(['bake_ask', 'bake_unseen'])
    assert 'Deutsch: 2 of 7 texts have no translation' in page
    assert '<code>bake_ask</code>, <code>bake_unseen</code>' in page
    page = start_page(list(records[1]['texts']['de']))
    assert 'Deutsch: no text has a translation, so all pictures show English.' in page


def test_artificial_language(run, tmp_path):
    """Nobody translates it, so the page has to explain it."""
    path = run / catalogue.STEPS
    make(run, tmp_path / 'out')
    text = path.read_text(encoding='utf-8').replace('"de"', '"qps_ploc"')
    path.write_text(text, encoding='utf-8')
    make(run, tmp_path / 'other')

    page = (tmp_path / 'out/bake-screens.html').read_text(encoding='utf-8')
    assert 'One language is artificial' not in page
    page = (tmp_path / 'other/bake-screens.html').read_text(encoding='utf-8')
    assert 'One language is artificial' in page
    assert 'lang="qps-ploc"' in page


def listen(folder, *variables):
    """Run a story with the listener, and return what it has written down."""
    pytest.importorskip('robot')
    command = [sys.executable, '-m', 'robot', '--listener', str(catalogue.LISTENER)]
    command += ['--pythonpath', str(EXAMPLE), '--outputdir', str(folder)]
    for variable in variables:
        command += ['--variable', variable]
    result = subprocess.run(
        [*command, str(EXAMPLE / 'steps.robot')], capture_output=True, text=True, check=False
    )
    assert result.returncode == 0, result.stdout
    commands = (folder / 'commands.txt').read_text(encoding='utf-8').splitlines()
    return catalogue.read_lines(folder / catalogue.STEPS), commands


def test_listener(tmp_path):
    """The listener sees steps that call a keyword of the library, and dialogs inside of one."""
    records, commands = listen(tmp_path)
    assert [record for record in records if record['kind'] == 'error'] == []
    steps = [record for record in records if record['kind'] == 'step']
    assert [(step['step'], step['inside']) for step in steps] == [
        ('Open Page bake/main', False),
        ('The cook waits for 20 ms', False),
        ('The cook stops baking', True),
        ('The cook stops baking', False),
    ]
    assert list(steps[0]['screens']) == ['en', 'de']
    # The dialog needs some time to come back in another language.
    assert all(screen['dialog'] for screen in steps[2]['screens'].values())
    assert commands[-1] != 'preview'
    assert 'wait 20' in commands
    image = next(record for record in records if record['kind'] == 'image')
    assert image['texts']['de'] == {'bake_title': ['Bake'], 'left': ['1', '%d']}
    assert image['untranslated'] == {'en': [], 'de': ['bake_title']}


def test_listener_with_one_language(tmp_path):
    """An image with one fixed language does not have the command to show another one."""
    records, commands = listen(tmp_path, 'CODES:en')
    assert [record for record in records if record['kind'] == 'error'] == []
    assert not [command for command in commands if command.startswith('preview')]
    assert list(records[2]['screens']) == ['en']


def test_listener_after_an_error(tmp_path):
    """The story goes on in its own language, also if another one does not work."""
    records, commands = listen(tmp_path, 'CODES:en,fr', 'BROKEN:fr')
    errors = {record['message'] for record in records if record['kind'] == 'error'}
    assert errors == {'The device does not answer'}
    previews = [command for command in commands if command.startswith('preview')]
    assert previews[:2] == ['preview fr', 'preview']
    assert previews[-1] == 'preview'
