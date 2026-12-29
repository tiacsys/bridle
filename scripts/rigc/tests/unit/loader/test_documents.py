# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Unit: loader.documents -- the document model.

Two contracts live here: content/fragment filename CONSTRUCTION
(construct-don't-parse: filenames derive from the rig's own declared
name: and a selected axis value, NEVER from the folder the rig happens
to live in), and require()'s missing-key structure (a stable contract --
code, severity, anchor -- even though the wording itself is a
no-golden diagnostic, hand-differentialed separately, not duplicated
here). A content document has no metadata/content key split to enforce:
board:/sockets: are not rig.yml metadata, so nothing about a content
document needs to reject them specially.

The anchor-line contract rides along: an anchor carries the VALUE node's
start line (a scalar value sits on its key's line; a nested mapping
starts on the first entry's line, one below its key).
"""

from __future__ import annotations

from pathlib import Path
from textwrap import dedent

import pytest
import yaml

from rigc.diag import Diagnostic, LoadError, SourceRef
from rigc.loader.documents import Val, as_mapping, content_file_name, parse_marked, require


def _ref(d: Diagnostic, i: int = 0) -> SourceRef:
    """First anchor of a diagnostic, mypy-narrowed (refs entries may be
    None by type; these tests assert presence)."""
    ref = d.refs[i]
    assert ref is not None
    return ref


def _doc(tmp_path: Path, text: str, name: str = "content.yml") -> Val:
    path = tmp_path / name
    path.write_text(dedent(text))
    return parse_marked(str(path))


# --------------------------------------------------- filename construction


def test_content_file_is_name_dot_yml() -> None:
    assert content_file_name("nucleo_datalogger") == "nucleo_datalogger.yml"


def test_construction_uses_the_name_value_alone() -> None:
    """No hidden inputs: same name, same result -- there is no folder
    parameter to parse a name out of. (Fragment-stem construction lives
    in axes.py -- the hwmv2 seam -- and is tested in test_axes.py.)"""
    assert content_file_name("other") == "other.yml"


# ------------------------------------------------------------- require()


def test_require_present_key_returns_it_with_no_diagnostics(tmp_path: Path) -> None:
    doc = _doc(tmp_path, "name: x\n")
    val, diags = require(doc, "name", "rig")
    assert val is not None and val.value == "x"
    assert diags == []


def test_require_missing_key_is_a_lang_schema_error_anchored_at_container(tmp_path: Path) -> None:
    doc = _doc(tmp_path, "other: 1\n")
    val, diags = require(doc, "name", "rig")
    assert val is None
    assert len(diags) == 1
    d = diags[0]
    assert d.severity == "error"
    assert d.code == "lang-schema"
    assert d.refs == (doc.src,)  # anchored at the CONTAINER, not a key


# -------------------------------------------- documents that do not parse


def test_unparseable_document_is_an_anchored_lang_parse(tmp_path: Path) -> None:
    path = tmp_path / "rig.yml"
    for text, line in (
        ("a: 1\nb: [2\n", 3),  # flow sequence never closed: noticed at the end
        ("a: 1\n  b: 2\n", 2),  # bad indentation
        ("", 1),
        ("# only a comment\n", 1),
        ("a: 1\n? [x, y]\n: 2\n", 2),  # a key that is not a name
    ):
        path.write_text(text)
        with pytest.raises(LoadError) as excinfo:
            parse_marked(str(path))
        (d,) = excinfo.value.diags
        assert d.code == "lang-parse", text
        assert (_ref(d).file, _ref(d).line) == (str(path), line), text


def test_unreadable_files_are_lang_parse(tmp_path: Path) -> None:
    binary = tmp_path / "binary.yml"
    binary.write_bytes(b"\xff\xfe\x00\x01")
    control = tmp_path / "control.yml"
    control.write_bytes(b"a: \x07\n")
    for path in (tmp_path / "absent.yml", tmp_path, binary, control):
        with pytest.raises(LoadError) as excinfo:
            parse_marked(str(path))
        (d,) = excinfo.value.diags
        assert d.code == "lang-parse"
        assert str(path) in d.message  # no position to anchor, so the message names it


def test_as_mapping_refuses_other_shapes_at_their_own_line(tmp_path: Path) -> None:
    doc = _doc(tmp_path, "a: 1\nb:\n  - x\n")
    with pytest.raises(LoadError) as excinfo:
        as_mapping(doc.value["b"], "b")
    (d,) = excinfo.value.diags
    assert d.code == "lang-schema"
    assert _ref(d).line == 3


# ------------------------------------------------------------ YAML scalars


def test_integers_read_as_every_other_yaml_reader_does(tmp_path: Path) -> None:
    text = "[010, 1:30, 0x48, 0b11, 1_000, -7, 0, 08]\n"
    values = [v.value for v in _doc(tmp_path, text).value]
    assert values == yaml.safe_load(text)
    assert values == [8, 90, 72, 3, 1000, -7, 0, "08"]


def test_a_number_keeps_its_spelling_and_is_not_a_string(tmp_path: Path) -> None:
    doc = _doc(tmp_path, 'a: 010\nb: 1.10\nc: "1.10"\nd: rev\n').value
    assert [doc[k].text for k in "abcd"] == ["010", "1.10", "1.10", "rev"]
    assert [doc[k].is_string for k in "abcd"] == [False, False, True, True]


def test_an_int_tag_on_a_non_number_is_lang_parse(tmp_path: Path) -> None:
    with pytest.raises(LoadError) as excinfo:
        _doc(tmp_path, "a: 1\nb: !!int foo\n")
    (d,) = excinfo.value.diags
    assert d.code == "lang-parse"
    assert _ref(d).line == 2
