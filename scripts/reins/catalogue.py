#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Make web pages with all screens of the samples, for translators and designers.

This builds the samples below for the simulator and runs their stories. After each step,
a listener takes a picture in each language of the image. The result is a folder with
HTML pages and pictures. It needs no server and no network, and nobody has to build
anything to look at it.

With --build and --stories, it does the same for an app of your own. That image needs the
options in CONFIGS.
"""

import argparse
import hashlib
import html
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import zlib
from dataclasses import dataclass, field
from pathlib import Path

BRIDLE = Path(__file__).resolve().parents[2]
LISTENER = BRIDLE / 'scripts/robot/CatalogueListener.py'

BOARD = 'native_sim/native/64'
SNIPPETS = ('reins-sim', 'reins-shell')

# Without them, a picture depends on the speed of the PC.
CONFIGS = (
    'CONFIG_REINS_SHELL_TIME=y',
    'CONFIG_NATIVE_SIM_SLOWDOWN_TO_REAL_TIME=n',
    'CONFIG_REINS_TRANSITION_NONE=y',
    'CONFIG_SDL_DISPLAY_USE_HARDWARE_ACCELERATOR=n',
)
# All languages that come with Reins, and what they need
LANGUAGES = (
    'CONFIG_ZBUS=y',
    'CONFIG_REINS_SETTINGS=y',
    'CONFIG_REINS_LANGUAGE_DE=y',
)
# It shows each text longer. That helps a developer, but nobody translates it.
ARTIFICIAL = 'CONFIG_REINS_LANGUAGE_PSEUDO=y'
ARTIFICIAL_CODE = 'qps_ploc'

# The listener writes the first one, and the check for texts that do not fit the second one,
# see "reins fit".
STEPS = 'steps.jsonl'
FINDINGS = 'fit.jsonl'
# Everything that the pages show, also for --effects, and the names of all files
DATA = 'catalogue.json'

PROBLEMS = {
    'cut': 'is cut off',
    'shortened': 'is too long and ends in dots',
    'covered': 'is covered by something else',
}

# A finding without one of these says nothing.
REQUIRED = {'page', 'language', 'text', 'problem'}

# The language of the pages themselves
PAGE_LANGUAGE = 'en'

DIALOG_KINDS = {'message': 'a message', 'confirm': 'a question', 'choice': 'a choice'}


@dataclass
class Sample:
    """An image, and the stories that run in it."""

    title: str
    stories: list
    configs: list = field(default_factory=list)
    # Stories that only work without --extra-conf
    without_options: list = field(default_factory=list)


SAMPLES = {
    'launcher': Sample('Launcher with two apps', ['apps.robot']),
    # The alarm story waits for the end of a baking time of 2 minutes. The other stories
    # need less than the first minute.
    'oven': Sample(
        'Oven', ['baking.robot', 'monitor.robot'], ['CONFIG_BAKING_SECONDS_PER_MINUTE=20']
    ),
    # This story checks that all effects are off.
    'gallery': Sample(
        'Gallery',
        ['pages.robot'],
        without_options=['The Developer Sees All Elements Of Reins'],
    ),
}


#
# Pictures
#


def ppm_to_png(data):
    """Convert a picture of "reins capture". This is so simple that it needs no library."""
    match = re.match(rb'P6\n(\d+) (\d+)\n255\n', data)
    if not match:
        raise ValueError('This is not a picture of "reins capture"')
    width, height = int(match[1]), int(match[2])
    pixels = data[match.end() :]
    if len(pixels) != 3 * width * height:
        raise ValueError('The picture is not complete')

    def chunk(name, content):
        checksum = zlib.crc32(name + content)
        return struct.pack('>I', len(content)) + name + content + struct.pack('>I', checksum)

    # Each row starts with the number of its filter, 0 is none.
    rows = b''.join(b'\0' + pixels[y * 3 * width : (y + 1) * 3 * width] for y in range(height))
    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(rows, 9))
    return png + chunk(b'IEND', b''), (width, height)


def add_picture(source, files):
    """Add a picture to the files of the catalogue. Equal pictures get the same name."""
    png, size = ppm_to_png(source.read_bytes())
    name = f'pictures/{hashlib.sha256(png).hexdigest()[:16]}.png'
    files[name] = png
    return name, size


#
# What the stories have left
#


def read_lines(path):
    """Read a file with one JSON object in each line."""
    lines = path.read_text(encoding='utf-8').splitlines()
    return [json.loads(line) for line in lines if line.strip()]


def read_run(folder, files, name, title):
    """Turn the output folder of Robot Framework into the description of an image."""
    image = {
        'name': name,
        'title': title,
        'languages': {},
        'texts': {},
        'untranslated': {},
        'size': None,
        'stories': [],
        'findings': [],
        'problems': [],
        'left_out': [],
    }
    # The story that has started and not ended yet
    running = None
    for number, line in enumerate((folder / STEPS).read_text(encoding='utf-8').splitlines(), 1):
        try:
            record = json.loads(line)
        except ValueError:
            image['problems'].append(f'{STEPS}, line {number}: this is not JSON')
            continue
        kind = record.pop('kind')
        if kind in ('story', 'end'):
            if running and kind == 'story':
                image['problems'].append(f'{running}: the story has not ended')
            running = record['story'] if kind == 'story' else None
        if kind == 'image':
            image.update(record)
            # The source is always on the left.
            main = main_language(image)
            image['languages'] = {main: '', **image['languages']}
        elif kind == 'story':
            image['stories'].append({**record, 'steps': []})
        elif kind == 'step':
            for screen in record['screens'].values():
                screen['picture'], image['size'] = add_picture(folder / screen['picture'], files)
            image['stories'][-1]['steps'].append(
                {key: record[key] for key in ('step', 'inside', 'screens')}
            )
        elif kind == 'error' or not record['passed']:
            image['problems'].append(f'{record["story"]}: {record["message"]}')

    if running:
        image['problems'].append(f'{running}: the story has not ended')
    if (folder / FINDINGS).exists():
        image['findings'], problems = read_findings(folder / FINDINGS)
        image['problems'] += problems
    return image


def read_findings(path):
    """Read what the check has found, and what is wrong with this file.

    A catalogue without a finding would look as if everything fits.
    """
    findings = []
    problems = []
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        place = f'{path.name}, line {number}'
        try:
            record = json.loads(line)
        except ValueError:
            problems.append(f'{place}: this is not JSON')
            continue
        if missing := REQUIRED - record.keys():
            problems.append(f'{place}: no {", ".join(sorted(missing))}')
            continue
        if record['problem'] not in PROBLEMS:
            problems.append(f'{place}: unknown problem "{record["problem"]}"')

        # Two stories can find the same thing.
        finding = {
            key: record.get(key) for key in ('page', 'dialog', 'language', 'id', 'text', 'problem')
        }
        if finding not in findings:
            findings.append(finding)
    return findings, problems


def is_on(finding, language, screen):
    """Tell whether a finding is about this picture. The numbers may be different.

    A text without an identifier has the one of the element around it in the finding.
    """
    if (finding['page'], finding['dialog'], finding['language']) != (
        screen['page'],
        screen['dialog'],
        language,
    ):
        return False
    return any(
        element.get('id') in (None, finding['id'])
        and without_numbers(finding['text']) in map(without_numbers, texts_of(element))
        for element in screen['elements']
    )


#
# Screens
#


def texts_of(element):
    """Return the texts of an element: a row of a list can have two."""
    return [element[key] for key in ('text', 'detail') if key in element]


def without_numbers(text):
    """The same text with another temperature is not another screen."""
    return re.sub(r'\d+', '0', text)


def signature(screen):
    """Two screens with the same signature have the same texts, apart from numbers."""
    elements = [
        [element.get('id'), *map(without_numbers, texts_of(element))]
        for element in screen['elements']
        if element.get('id') or texts_of(element)
    ]
    return json.dumps([screen['page'], screen['dialog'], elements], ensure_ascii=False)


def main_language(image):
    """The sources are in English, so this language decides what is the same screen."""
    return 'en' if 'en' in image['languages'] else next(iter(image['languages']))


def find_screens(image):
    """Return each screen once, by its signature, as the first step that shows it.

    A step has the pictures of all languages in "screens", and "place" is its number.
    """
    found = {}
    for story_number, story in enumerate(image['stories'], 1):
        for step_number, step in enumerate(story['steps'], 1):
            key = signature(step['screens'][main_language(image)])
            place = f'story-{story_number}-step-{step_number}'
            found.setdefault(key, {**step, 'story': story['story'], 'place': place})
    return found


# The placeholders of printf()
PLACEHOLDER = re.compile(r'%%|%([-+ #0]*\d*)(?:\.\d+)?(?:hh|h|ll|l|z)?([diuxXsc])')


def pattern_of(text):
    """Make a pattern from a text for printf()."""
    pattern = ''
    end = 0
    for match in PLACEHOLDER.finditer(text):
        pattern += re.escape(text[end : match.start()])
        end = match.end()
        layout, kind = match.groups()
        if kind is None:
            pattern += '%'
        elif kind in 'diu':
            # A width adds spaces, and a sign can be a plus.
            pattern += r' *[-+]?\d+ *' if layout else r'-?\d+'
        else:
            pattern += '.+'
    return pattern + re.escape(text[end:])


def is_only_placeholder(text):
    """Tell whether a text has no words of its own. It would fit to everything."""
    return bool(PLACEHOLDER.search(text)) and not re.search(r'[^\W_]', PLACEHOLDER.sub('', text))


def is_form(form, text):
    """Tell whether a visible text comes from this text for printf()."""
    if is_only_placeholder(form):
        return False
    if re.fullmatch(pattern_of(form), text, re.DOTALL):
        return True
    # The display shortens a text that is too long. A few letters say too little.
    start = text.removesuffix('...')
    return 3 <= len(start) < len(text) and any(
        re.fullmatch(pattern_of(form[:end]), start, re.DOTALL) for end in range(3, len(form))
    )


def text_ids(image, visible):
    """Find the identifiers that can stand behind a text, given in some languages.

    Two texts can be the same in one language and different in another one, so an
    identifier has to fit in all languages.
    """
    found = None
    for language, text in visible.items():
        ids = {
            identifier
            for identifier, forms in image['texts'].get(language, {}).items()
            if any(is_form(form, text) for form in forms)
        }
        found = ids if found is None else found & ids
    return sorted(found or ())


def is_aligned(screens):
    """Tell whether the elements of all languages belong together by their number.

    A long text can push another element out of the display.
    """
    return len({len(screen['elements']) for screen in screens.values()}) == 1


def rows_of(image, screens):
    """List the texts of a screen: the identifiers, and the text in each language."""
    rows = []
    main = main_language(image)
    aligned = is_aligned(screens)
    for index, element in enumerate(screens[main]['elements']):
        for number, text in enumerate(texts_of(element)):
            if not re.search(r'[^\W\d_]{2}', text):
                # Only a number, a symbol or a unit such as °C
                continue
            visible = {main: text}
            for language, screen in screens.items():
                if aligned:
                    others = texts_of(screen['elements'][index])
                else:
                    same = [e for e in screen['elements'] if e.get('id') == element.get('id')]
                    others = texts_of(same[0]) if element.get('id') and len(same) == 1 else []
                if number < len(others):
                    visible[language] = others[number]
            row = (text_ids(image, visible), visible)
            if row not in rows:
                rows.append(row)
    return rows


#
# Pages
#

STYLE = '''
:root { color-scheme: light dark; --back: #fff; --text: #1b1b1b; --soft: #5c5c5c;
  --line: #d4d4d4; --box: #f4f4f4; --link: #0b57a4; --bad: #a11; --bad-box: #fdeaea; }
@media (prefers-color-scheme: dark) {
  :root { --back: #17181a; --text: #e8e8e8; --soft: #a8a8a8; --line: #3c3e42;
    --box: #222427; --link: #8ab8f5; --bad: #ff9d9d; --bad-box: #3a2022; } }
body { background: var(--back); color: var(--text); margin: 0 auto; padding: 1rem 1.5rem 4rem;
  max-width: 76rem; font: 16px/1.5 system-ui, sans-serif; }
a { color: var(--link); } nav { color: var(--soft); }
h1 { font-size: 1.7rem; margin: .8rem 0 .3rem; }
h2 { font-size: 1.25rem; margin: 2.6rem 0 .6rem; border-top: 1px solid var(--line);
  padding-top: 1rem; }
h3 { font-size: 1rem; margin: 1.2rem 0 .4rem; }
p, ul { max-width: 46rem; } .soft { color: var(--soft); }
img { display: block; border: 1px solid var(--line); }
figure { margin: 0; } figcaption { margin-bottom: .4rem; }
.steps, .languages { display: flex; flex-wrap: wrap; gap: 1.6rem; align-items: flex-end;
  padding: 0; margin: 1rem 0; list-style: none; max-width: none; }
.languages { align-items: flex-start; }
.steps ul { padding: 0; margin: 0 0 .4rem; list-style: none; }
.scroll { overflow-x: auto; }
table { border-collapse: collapse; font-size: .92rem; margin: 1rem 0; }
th, td { border: 1px solid var(--line); padding: .3rem .6rem; text-align: left;
  vertical-align: top; white-space: pre-line; }
th { background: var(--box); } code { font-size: .92em; }
.finding { color: var(--bad); background: var(--bad-box); padding: .2rem .5rem;
  margin-top: .4rem; font-size: .9rem; }
td.same { color: var(--soft); font-style: italic; }
'''

escape = html.escape


def page(title, content, home=True):
    """Return a complete HTML page."""
    back = '<nav><a href="index.html">All pages of this catalogue</a></nav>' if home else ''
    return (
        '<!DOCTYPE html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n'
        '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
        f'<title>{escape(title)}</title>\n<style>{STYLE}</style>\n</head>\n<body>\n{back}\n'
        f'<h1>{escape(title)}</h1>\n{content}\n</body>\n</html>\n'
    )


def width_of(image):
    """Text next to a picture gets as wide as the picture and its frame."""
    return f' style="width: {image["size"][0] + 2}px"'


def language_attribute(language):
    """Tell a screen reader that something is not in the language of the page."""
    return '' if language == PAGE_LANGUAGE else f' lang="{escape(language.replace("_", "-"))}"'


def picture(image, language, screen):
    """Return a picture, with the findings of the check below it."""
    width, height = image['size']
    texts = [text for element in screen['elements'] for text in texts_of(element) if text]
    describe = f'{screen_title(screen)}: {", ".join(texts)}'
    result = (
        f'<a href="{screen["picture"]}"><img src="{screen["picture"]}" width="{width}" '
        f'height="{height}" alt="{escape(describe)}"{language_attribute(language)} '
        f'loading="lazy"></a>'
    )
    for finding in image['findings']:
        if is_on(finding, language, screen):
            result += f'<div class="finding">{describe_finding(finding)}</div>'
    return result


def describe_finding(finding):
    """Return one finding as a sentence."""
    problem = PROBLEMS.get(finding['problem'], f'has the problem "{finding["problem"]}"')
    return f'“{escape(finding["text"])}” {escape(problem)}.'


def sentence(step):
    """Return the sentence of a step."""
    return escape(step['step'] + (' (on the way)' if step['inside'] else ''))


def story_page(image, language):
    """Return the page with all stories of an image in one language."""
    content = [
        '<p>Each story shows how somebody uses the device, step by step. Below the steps is '
        'what the display shows after them. <i>On the way</i> means that the step goes on after '
        'the picture. Click on a picture to see it alone.</p>'
    ]
    suite = None
    for story_number, story in enumerate(image['stories'], 1):
        if story['suite'] != suite:
            suite = story['suite']
            content.append(
                f'<h2>{escape(suite)}</h2>\n<p class="soft">{escape(story["about"])}</p>'
            )
        content.append(f'<h3>{escape(story["story"])}</h3>\n<ol class="steps">')
        # Many steps only check something. Those with the same picture share it.
        groups = []
        for number, step in enumerate(story['steps'], 1):
            screen = step['screens'][language]
            if not groups or groups[-1][1]['picture'] != screen['picture']:
                groups.append(([], screen))
            place = f'story-{story_number}-step-{number}'
            groups[-1][0].append(f'<li id="{place}">{sentence(step)}</li>')
        for steps, screen in groups:
            sentences = ''.join(steps)
            content.append(
                f'<li{width_of(image)}><ul>{sentences}</ul>{picture(image, language, screen)}</li>'
            )
        content.append('</ol>')
    return page(f'{image["title"]}: stories, {image["languages"][language]}', '\n'.join(content))


def screen_title(screen):
    """Return the heading of a screen."""
    title = f'Page {screen["page"]}'
    if screen['dialog']:
        title += f' with {DIALOG_KINDS.get(screen["dialog"]["kind"], "a dialog")}'
        if screen['dialog']['system']:
            title += ' of the system'
    return title


def language_row(image, screens, note=''):
    """Return the pictures of a screen in all languages, next to each other."""
    figures = ''.join(
        f'<li{width_of(image)}><figure><figcaption>{escape(name)}{note}</figcaption>'
        f'{picture(image, language, screens[language])}</figure></li>'
        for language, name in image['languages'].items()
        if language in screens
    )
    return f'<ul class="languages">{figures}</ul>'


def text_table(image, rows, missing='(not visible)'):
    """Return a table with one text in each row, and one language in each column."""
    main = main_language(image)
    names = ''.join(f'<th>{escape(name)}</th>' for name in image['languages'].values())
    lines = []
    for ids, texts in rows:
        cells = [' '.join(f'<code>{escape(i)}</code>' for i in ids) or '–']
        line = f'<td>{cells[0]}</td>'
        for language in image['languages']:
            text = texts.get(language)
            same = language != main and text == texts[main] and ids
            attributes = ' class=same' if same else ''
            if text:
                attributes += language_attribute(language)
            line += f'<td{attributes}>{escape(text or missing)}</td>'
        lines.append(f'<tr>{line}</tr>')
    return (
        f'<div class="scroll"><table>\n<tr><th>Name of the text</th>{names}</tr>\n'
        + '\n'.join(lines)
        + '\n</table></div>'
    )


def screen_page(image, effects):
    """Return the page with each screen of an image in all languages."""
    content = [
        '<p>Each screen is here once, in all languages of the image. The table below it lists '
        'the visible texts.</p>\n<ul>\n'
        '<li>The <b>name of the text</b> is what a translation refers to. Two names mean '
        'that two texts of the device are the same here.</li>\n'
        '<li><b>–</b> means that the text has no name, so nobody can translate it.</li>\n'
        '<li><i>Gray</i> means that the text is the same as in the source. Either it is not '
        'translated yet, or it is the same word. The start page lists the texts without a '
        'translation.</li>\n</ul>'
    ]
    if ARTIFICIAL_CODE in image['languages']:
        content.append(
            '<p>One language is artificial. It shows each English text longer and in brackets. '
            'A text without brackets has no name, and a place that is too small for this '
            'language may also be too small for a translation.</p>'
        )
    used = set()
    main = main_language(image)
    for number, (key, step) in enumerate(find_screens(image).items(), 1):
        screens = step['screens']
        rows = rows_of(image, screens)
        used.update(identifier for ids, _ in rows for identifier in ids)
        title = f'{number}. {screen_title(screens[main])}'
        content.append(f'<h2 id="{number}">{escape(title)}</h2>')
        content.append(
            f'<p class="soft">First seen in: <a href="{image["name"]}-{main}.html#{step["place"]}">'
            f'{escape(step["story"])}, {sentence(step)}</a></p>'
        )
        if key in effects:
            content.append(language_row(image, screens, ', plain'))
            content.append(
                language_row(effects_image(image, effects), effects[key], ', with effects')
            )
        else:
            content.append(language_row(image, screens))
        if rows:
            missing = '(not visible)' if is_aligned(screens) else '(not found)'
            content.append(text_table(image, rows, missing))

    unused = [
        # A text with a number has several forms, each on its own line.
        ([name], {code: '\n'.join(texts[name]) for code, texts in image['texts'].items()})
        for name, forms in image['texts'].get(main, {}).items()
        if name not in used and not all(map(is_only_placeholder, forms))
    ]
    if unused:
        content.append(
            '<h2>Texts without a picture</h2>\n<p>No story shows these texts. They are in the '
            'image, and need a translation as well.</p>'
        )
        content.append(text_table(image, unused))
    return page(f'{image["title"]}: screens in all languages', '\n'.join(content))


def effects_image(image, effects):
    """The findings are about the plain pictures, so the others are without them."""
    size = next((screens['_size'] for screens in effects.values()), image['size'])
    return {**image, 'findings': [], 'size': size}


def find_effects(image, others):
    """Return the screens with a dialog from another run, by their signature."""
    for other in others:
        if other['name'] == image['name']:
            return {
                key: {**step['screens'], '_size': other['size']}
                for key, step in find_screens(other).items()
                if step['screens'][main_language(other)]['dialog']
            }
    return {}


def page_list(image):
    """Return the links to all pages of an image."""
    name = image['name']
    lines = [
        f'<li><a href="{name}-screens.html">All screens, with all languages next to each '
        f'other</a>: {len(find_screens(image))} screens</li>'
    ]
    for language, title in image['languages'].items():
        lines.append(
            f'<li><a href="{name}-{language}.html">Stories, {escape(title)}</a>: '
            f'{len(image["stories"])} stories, step by step</li>'
        )
    return '<ul>\n' + '\n'.join(lines) + '\n</ul>'


def translation_notes(image):
    """Tell which texts have no translation. The device shows them in English."""
    notes = []
    for language, missing in image['untranslated'].items():
        if not missing:
            continue
        name = escape(image['languages'].get(language, language))
        if len(missing) == len(image['texts'][language]):
            notes.append(
                f'<div class="finding">{name}: no text has a translation, so all pictures '
                'show English.</div>'
            )
        else:
            texts = ', '.join(f'<code>{escape(identifier)}</code>' for identifier in missing)
            notes.append(
                f'<div class="finding">{name}: {len(missing)} of '
                f'{len(image["texts"][language])} texts have no translation, so they are in '
                f'English: {texts}</div>'
            )
    return notes


def index_page(images):
    """Return the start page."""
    content = [
        '<p>These pages show what the user of a device sees. Pictures and sentences are from '
        'the stories that also test the device.</p>'
    ]
    for image in images:
        content.append(f'<h2>{escape(image["title"])}</h2>')
        if image['size']:
            content.append(page_list(image))
        else:
            content.append('<p>There is no picture, because no step of a story has worked.</p>')
        content += translation_notes(image)
        if image['findings']:
            content.append(
                f'<h3>Texts that do not fit: {len(image["findings"])}</h3>\n'
                '<p>They are also below the pictures, if a picture shows them.</p>\n<ul>'
            )
            for finding in image['findings']:
                name = image['languages'].get(finding['language'], finding['language'])
                content.append(
                    f'<li>{escape(name)}, <code>{escape(finding["page"])}</code>: '
                    f'{describe_finding(finding)}</li>'
                )
            content.append('</ul>')
        for story in image['left_out']:
            content.append(
                f'<p>Left out, because it does not work with other options: {escape(story)}</p>'
            )
        for problem in image['problems']:
            content.append(f'<div class="finding">{escape(problem)}</div>')
    return page('Screens of the device', '\n'.join(content), home=False)


def add_pages(images, files, others=()):
    """Add all HTML pages to the files of the catalogue."""
    pages = {}
    for image in images:
        # Without a picture, the start page tells what is wrong.
        if image['size']:
            effects = find_effects(image, others)
            name = image['name']
            pages[f'{name}-screens.html'] = screen_page(image, effects)
            for language in image['languages']:
                pages[f'{name}-{language}.html'] = story_page(image, language)
    pages['index.html'] = index_page(images)
    files.update({name: text.encode() for name, text in pages.items()})


#
# The output folder
#


def read_data(folder):
    """Read the description of a catalogue, or return None if the folder is not one."""
    try:
        data = json.loads((folder / DATA).read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return None
    return data if isinstance(data, dict) and isinstance(data.get('files'), list) else None


def check_output(output):
    """Refuse to write into a folder with something else in it."""
    if output.exists() and any(output.iterdir()) and read_data(output) is None:
        raise SystemExit(f'{output} is not empty, and it is not a catalogue')


def write_data(output, data):
    """Write the description. Whoever stops the script finds the old or the new one."""
    new = output / f'{DATA}.new'
    new.write_text(json.dumps(data, ensure_ascii=False, indent=1), encoding='utf-8', newline='\n')
    new.replace(output / DATA)


def write_catalogue(output, files, images):
    """Replace an old catalogue, but no other file in the folder.

    The names of the files come first. So the next run can also clean up if this one stops.
    """
    check_output(output)
    output.mkdir(parents=True, exist_ok=True)
    for name in (read_data(output) or {'files': []})['files']:
        old = output / name
        if old.resolve().is_relative_to(output.resolve()):
            old.unlink(missing_ok=True)

    names = sorted(files)
    write_data(output, {'files': names})
    for name, content in files.items():
        (output / name).parent.mkdir(exist_ok=True)
        (output / name).write_bytes(content)
    write_data(output, {'files': names, 'images': images})


#
# Build and run
#


def build_sample(name, folder, extra_conf, more=()):
    """Build an image for the simulator."""
    command = ['west', 'build', '-d', str(folder), '-b', BOARD]
    for snippet in SNIPPETS:
        command += ['-S', snippet]
    command += [str(BRIDLE / 'samples/reins' / name), '--']
    command += [f'-D{config}' for config in (*CONFIGS, *LANGUAGES, *more, *SAMPLES[name].configs)]
    # The build folder remembers this option, so an empty one has to replace the last one.
    command.append(f'-DEXTRA_CONF_FILE={Path(extra_conf).resolve() if extra_conf else ""}')
    if subprocess.run(command, check=False).returncode != 0:
        raise SystemExit(f'The build of {name} has failed, see the messages above')


def names_of_stories(path):
    """Return the names of all stories in a file."""
    section = path.read_text(encoding='utf-8').split('*** Test Cases ***')[1].split('\n***')[0]
    return [line.strip() for line in section.splitlines() if re.match(r'[^\s#]', line)]


def select_stories(sample):
    """Return the stories that also work with other options, and those that do not."""
    stories = BRIDLE / 'samples/reins' / sample / 'stories'
    names = [n for file in SAMPLES[sample].stories for n in names_of_stories(stories / file)]
    left_out = SAMPLES[sample].without_options
    if missing := set(left_out) - set(names):
        raise SystemExit(f'{sample} has no story "{missing.pop()}" any more, see SAMPLES')
    return [name for name in names if name not in left_out], left_out


def run_stories(build, stories, folder, only=()):
    """Run stories with the listener that takes the pictures."""
    if folder.exists():
        old = {path.name for path in folder.iterdir()}
        if old and not old & {STEPS, 'output.xml'}:
            raise SystemExit(f'{folder} is not empty, and it is not from an earlier run')
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    command = ['robot', '--listener', str(LISTENER), '--outputdir', str(folder)]
    # The check for texts that do not fit looks at each new screen in all languages.
    for variable in (f'BUILD_DIR:{build.resolve()}', 'FIT_LANGUAGES:all'):
        command += ['--variable', variable]
    for name in only:
        command += ['--test', name]
    command += map(str, stories)
    subprocess.run(command, check=False)
    if not (folder / STEPS).exists():
        raise SystemExit('No story has started, see the output of Robot Framework above')


def copy_effects(folder, files):
    """Read a second catalogue, and take over the pictures of its dialogs."""
    others = read_data(folder)['images']
    for other in others:
        for screens in find_effects(other, others).values():
            for language in other['languages']:
                name = screens[language]['picture']
                files[name] = (folder / name).read_bytes()
    return others


def parse_arguments(arguments):
    """Read the command line."""
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
        allow_abbrev=False,
    )
    parser.add_argument(
        '-o',
        '--output',
        type=Path,
        default=Path('catalogue'),
        help='folder for the pages, default: %(default)s',
    )
    parser.add_argument(
        '-w',
        '--work',
        type=Path,
        default=Path('catalogue-build'),
        help='folder for builds and logs, default: %(default)s',
    )
    parser.add_argument(
        '--only',
        action='append',
        choices=SAMPLES,
        metavar='SAMPLE',
        help=f'only this sample, can be repeated: {", ".join(SAMPLES)}',
    )
    parser.add_argument(
        '--extra-conf',
        metavar='FILE',
        help='options for all samples, for example with effects; leaves out stories that only '
        'work without them, and names these on the start page',
    )
    parser.add_argument(
        '--artificial',
        action='store_true',
        help='add the artificial language, which shows each text longer',
    )
    parser.add_argument(
        '--effects',
        type=Path,
        metavar='FOLDER',
        help='another catalogue, its dialogs appear below the plain ones',
    )
    parser.add_argument(
        '--build',
        type=Path,
        metavar='FOLDER',
        help='build folder of an app of your own, instead of the samples',
    )
    parser.add_argument(
        '--stories', type=Path, nargs='+', metavar='FILE', help='stories for --build'
    )
    parser.add_argument('--title', default='My app', help='title for --build')
    options = parser.parse_args(arguments)
    if bool(options.build) != bool(options.stories):
        parser.error('--build and --stories belong together')
    if options.build and (options.only or options.extra_conf or options.artificial):
        parser.error('--only, --extra-conf and --artificial are for the samples')
    if options.work.resolve() == options.output.resolve():
        parser.error('--work and --output are the same folder')
    if options.effects:
        if options.effects.resolve() == options.output.resolve():
            parser.error('--output and --effects are the same folder')
        if 'images' not in (read_data(options.effects) or {}):
            parser.error(f'{options.effects} is not a finished catalogue')
    return options


def main(arguments=None):
    """Build, run, and write the pages."""
    options = parse_arguments(arguments)
    if not shutil.which('robot'):
        raise SystemExit('Robot Framework is missing, see zephyr/requirements-reins.txt')
    check_output(options.output)
    # No windows, unless somebody asks for them.
    os.environ.setdefault('SDL_VIDEODRIVER', 'dummy')

    runs = []
    left_out = {}
    if options.build:
        runs.append((options.work / 'app-stories', 'app', options.title))
        run_stories(options.build, options.stories, runs[-1][0])
    else:
        names = options.only or list(SAMPLES)
        # A wrong name has to come up before the first build.
        selected = {name: select_stories(name) for name in names} if options.extra_conf else {}
        for name in names:
            build = options.work / name
            # The build folder remembers an option, so it has to be there in both cases.
            artificial = ARTIFICIAL if options.artificial else ARTIFICIAL.replace('=y', '=n')
            build_sample(name, build, options.extra_conf, [artificial])
            stories = BRIDLE / 'samples/reins' / name / 'stories'
            files = [stories / story for story in SAMPLES[name].stories]
            runs.append((options.work / f'{name}-stories', name, SAMPLES[name].title))
            only, left_out[name] = selected.get(name, ([], []))
            run_stories(build, files, runs[-1][0], only)

    # The old catalogue stays until everything for the new one is there.
    files = {}
    images = [read_run(folder, files, name, title) for folder, name, title in runs]
    for image in images:
        image['left_out'] = left_out.get(image['name'], [])
    others = copy_effects(options.effects, files) if options.effects else []
    add_pages(images, files, others)
    write_catalogue(options.output, files, images)

    for image in images:
        for story in image['left_out']:
            print(f'Left out: {image["title"]}, {story}')
    problems = [problem for image in images for problem in image['problems']]
    for problem in problems:
        print(f'Problem: {problem}', file=sys.stderr)
    print(f'The catalogue is in {options.output / "index.html"}')
    return 1 if problems else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit('Stopped')
