#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Put the page of the telemetry and its libraries into one HTML file."""

import argparse
import re
from pathlib import Path

PAGE = Path(__file__).resolve().parents[2] / 'subsys' / 'telemetry' / 'web'


def bundle(source: Path = PAGE) -> str:
    """Return the page. It needs no other file and no network."""

    def read(name: str) -> str:
        text = (source / name).read_text(encoding='utf-8')
        # The map is not part of the page.
        text = re.sub(r'^//# sourceMappingURL=.*\n?', '', text, flags=re.MULTILINE)
        if re.search(r'</(script|style)', text, re.IGNORECASE):
            raise ValueError(f'{name} contains the end of an HTML element')
        # The license of a library stays with its code.
        license_file = (source / name).parent / 'LICENSE'
        if license_file.exists():
            text = f'/*!\n{license_file.read_text(encoding="utf-8")}*/\n{text}'
        return text

    page = (source / 'index.html').read_text(encoding='utf-8')
    page, styles = re.subn(
        r'<link rel="stylesheet" href="([^"]+)">',
        lambda match: f'<style>\n{read(match[1])}</style>',
        page,
    )
    page, scripts = re.subn(
        r'<script src="([^"]+)"></script>',
        lambda match: f'<script>\n{read(match[1])}</script>',
        page,
    )
    if not styles or not scripts:
        raise ValueError('index.html contains no style or no script')
    return page


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('output', type=Path, help='the HTML file to write')
    args = parser.parse_args()
    args.output.write_text(bundle(), encoding='utf-8')


if __name__ == '__main__':
    main()
