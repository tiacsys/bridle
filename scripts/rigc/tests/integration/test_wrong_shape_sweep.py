# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""No YAML value of the wrong shape crashes the loader. HERMETIC.

One valid rig, using every key the loader reads: both axes, both delta
stages, wires, config, params, and a shield.yml of its own. Each value at
each position is replaced in turn by a null, a string, a number, a list and
a mapping, and the rig is loaded again. Whether a given replacement is
rejected is not judged here (some are legal: a rig may be named 3); that
the loader answers with diagnostics, in words meant for a user, is.

In-process, because the sweep is several hundred loads.
"""

from __future__ import annotations

import copy
import os
import shutil
from collections.abc import Iterator
from pathlib import Path
from typing import Any

import pytest
import yaml
from harness import FIXTURES_DIR, zephyr_base
from rigc import loader
from rigc.diag import LoadError, has_errors, render
from rigc.registry import load_types

_INCLUDES = [str(FIXTURES_DIR / "include"), str(Path(zephyr_base()) / "include")]
_STRAP_SHIELD = FIXTURES_DIR / "boards/rigs/strap-not-a-number/shields/fixture_strap"

_WRONG: dict[str, Any] = {"null": None, "str": "s", "int": 3, "list": ["l"], "map": {"k": "v"}}

_LOGGER = {"name": "log", "shield": "adafruit_data_logger", "socket": "nucleo_ard"}
_WIRE = {"from": "log.dl_sq", "to": "log2.dl_led1", "route": "adhoc"}

#: file name -> document. Together they load without a single error.
_DOCS: dict[str, dict[str, Any]] = {
    "rig.yml": {
        "rig": {
            "name": "r",
            "variants": {"list": ["a", {"name": "b"}], "default": "b"},
            "revision": {"format": "number", "default": "2", "revisions": [{"name": "2"}]},
        }
    },
    "r.yml": {
        "instances": [
            _LOGGER,
            {**_LOGGER, "name": "log2"},
            {
                "name": "temp",
                "shield": "fixture_strap",
                "socket": "grove_d2",
                "invert": False,
                "config": {"fs_addr": 0x48},
            },
            {
                "name": "key",
                "shield": "pilot_alt_button",
                "params": {"pab_key": {"zephyr,code": "INPUT_KEY_0"}},
            },
        ],
        "wires": [_WIRE, {**_WIRE, "to": "log2.dl_led2", "route": {"via": "D2"}}],
    },
    "r_b.yml": {
        "instances": [{"name": "temp", "config": {"fs_addr": 0x49}, "socket": "grove_d3"}],
        "add-instances": [{**_LOGGER, "name": "log3"}],
        "remove-wires": [{"from": _WIRE["from"], "to": _WIRE["to"]}],
        "add-wires": [{**_WIRE, "to": "log3.dl_led1"}],
    },
    "r_2.yml": {
        "instances": [{"name": "key", "shield": "adafruit_data_logger"}],
        "remove-instances": ["temp"],
    },
    "shield.yml": {
        "shields": [
            {
                "name": "fixture_strap",
                "template": True,
                "revisions": {"list": ["1"], "default": "1"},
            }
        ]
    },
}


def _positions(node: Any, path: tuple[Any, ...] = ()) -> Iterator[tuple[Any, ...]]:
    items: Any = ()
    if isinstance(node, dict):
        items = node.items()
    elif isinstance(node, list):
        items = enumerate(node)
    for key, value in items:
        yield (*path, key)
        yield from _positions(value, (*path, key))


def _replaced(doc: Any, path: tuple[Any, ...], value: Any) -> Any:
    doc = copy.deepcopy(doc)
    node = doc
    for key in path[:-1]:
        node = node[key]
    node[path[-1]] = value
    return doc


@pytest.fixture
def load(tmp_path: Path):
    """load(**{file name: document}) -> (diagnostics, rendered text), with
    every file not given left valid."""
    shield_dir = tmp_path / "shields" / "fixture_strap"
    shutil.copytree(_STRAP_SHIELD, shield_dir)
    types, _deps = load_types([str(FIXTURES_DIR / "dts" / "unified-connectors")], _INCLUDES)
    workdir = tmp_path / "work"
    workdir.mkdir()

    def _load(changed: dict[str, Any]) -> tuple[list[Any], str]:
        for name, doc in {**_DOCS, **changed}.items():
            path = shield_dir / name if name == "shield.yml" else tmp_path / name
            path.write_text(yaml.safe_dump(doc, sort_keys=False))
        try:
            _rig, diags, _deps = loader.load(
                os.fspath(tmp_path / "rig.yml"),
                os.fspath(workdir),
                shield_dirs=[os.fspath(shield_dir.parent), str(FIXTURES_DIR / "boards/shields")],
                board="b",
                types=types,
                include_dirs=_INCLUDES,
            )
        except LoadError as e:
            diags = list(e.diags)
        return diags, render(diags)

    return _load


def test_the_unedited_rig_loads(load) -> None:
    """The control: with an error of its own, the rig would stop most of
    the sweep before it reached the code under test."""
    diags, text = load({})
    assert not has_errors(diags), text


@pytest.mark.parametrize("name", _DOCS)
def test_no_wrong_shape_crashes_the_loader(name: str, load) -> None:
    failures = []
    for path in _positions(_DOCS[name]):
        for shape, value in _WRONG.items():
            where = f"{'.'.join(map(str, path))} = {shape}"
            try:
                _diags, text = load({name: _replaced(_DOCS[name], path, value)})
            except Exception as e:  # any escape at all is the finding
                failures.append(f"{where}: {type(e).__name__}: {e}")
                continue
            if "Val(" in text or "SourceRef(" in text:
                failures.append(f"{where}: internals in the message: {text}")
    assert not failures, "\n".join(failures)
