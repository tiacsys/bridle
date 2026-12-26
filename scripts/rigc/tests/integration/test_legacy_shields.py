# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Nothing outside the ``_legacy`` folders refers to an old shield.

A shield that was replaced by one for rigs lives on in
``boards/shields/<name>_legacy``, with its tests in
``tests/shields/<name>_legacy``. Removing it has to be as simple as deleting
these folders, so nothing else may name the folder, one of its shields or one
of their Kconfig symbols. The other direction is fine: the page of an old
shield points to the new one.

``KNOWN`` lists the places that still do. It may only get shorter.
"""

from __future__ import annotations

import re
from collections.abc import Iterator
from functools import cache
from pathlib import Path

import pytest
import yaml
from harness import REPO_ROOT

#: Files and folders that still refer to an old shield. A new entry means that
#: removing the shield gets harder: change the reference instead.
KNOWN = [
    ".github/workflows/qa-acceptance.yml",
    "boards/jsed/picoboy_color_plus/doc",
    "boards/nologo/mini_usb_rp2040/doc",
    "boards/nologo/mini_usb_rp2350/doc",
    "boards/shields/tcs_604_ard",
    "boards/shields/x_grove_testbed",
    "boards/tiac/coffeecaller/doc",
    "doc/bridle/app_boards.rst",
    "doc/bridle/rigs4zephyr/explanation/why-rigs.rst",
    "tests/shields/grove_led",
    "tests/shields/x_grove_testbed",
]

#: What was true for a release stays true, also after a shield is gone.
HISTORY = "doc/bridle/releases"

SEARCHED = [
    ".github",
    "CODEOWNERS",
    "boards",
    "cmake",
    "doc",
    "dts",
    "include",
    "modules",
    "samples",
    "scripts",
    "snippets",
    "tests",
]


def _is_below(path: str, folder: str) -> bool:
    return path == folder or path.startswith(folder + "/")


def _old_names() -> set[str]:
    names = set()
    for shield_yml in REPO_ROOT.glob("boards/shields/*_legacy/shield.yml"):
        names.add(shield_yml.parent.name)
        data = yaml.safe_load(shield_yml.read_text())
        for shield in data.get("shields") or [data["shield"]]:
            name = shield["name"]
            names.add(name)
            # tables write a range of shields as `<name>_d[0...31]`
            names.add(re.sub(r"(?<=_[a-z])\d+(_\w+)?$", "", name))
    return names | {
        f"{prefix}SHIELD_{name.upper()}" for name in names for prefix in ("", "CONFIG_")
    }


def _files() -> Iterator[Path]:
    for top in SEARCHED:
        path = REPO_ROOT / top
        yield from [path] if path.is_file() else (p for p in path.rglob("*") if p.is_file())


@cache
def _references() -> dict[str, list[str]]:
    """Each file outside the ``_legacy`` folders with the old names in it."""
    old = _old_names()
    found = {}
    for path in _files():
        relative = path.relative_to(REPO_ROOT)
        if any(p.endswith("_legacy") or p == "__pycache__" for p in relative.parts):
            continue
        try:
            words = set(re.findall(r"\w+", path.read_text(encoding="utf-8")))
        except UnicodeDecodeError:
            continue  # a picture
        if hits := words & old:
            found[relative.as_posix()] = sorted(hits)
    return found


def test_there_are_old_shields_to_look_for():
    """With the last old shield gone, this file and `KNOWN` can go as well."""
    assert _old_names()


def test_nothing_new_refers_to_an_old_shield():
    new = {
        path: names
        for path, names in _references().items()
        if not any(_is_below(path, known) for known in [*KNOWN, HISTORY])
    }
    assert not new, "use the new shield, or move this to a _legacy folder"


@pytest.mark.parametrize("known", KNOWN)
def test_known_reference_is_still_there(known: str):
    assert any(_is_below(path, known) for path in _references()), f"remove {known} from KNOWN"
