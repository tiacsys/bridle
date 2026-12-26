# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The sockets a rig declares, and their assignment per board and on the
command line. No board is involved here: which socket an assignment leads
to is tested in unit/analyzer/test_sockets.py."""

from __future__ import annotations

from pathlib import Path

from rigc.loader import load
from rigc.loader.documents import Val, parse_marked
from rigc.loader.sockets import load_board_files, parse_socket_decls, parse_socket_options
from rigc.model import ConnectorType, Rig, RigSocket

_TYPES = {
    "grove": ConnectorType(
        name="grove", positions={}, index2name={}, bus_proxies=[], stackable=False, cs_pool={}
    )
}
_DECLS = {"button_socket": RigSocket("button_socket", "grove")}


def _content(tmp_path: Path, text: str) -> Val:
    path = tmp_path / "rig.yml"
    path.write_text(text)
    return parse_marked(str(path))


def _board_file(tmp_path: Path, name: str, text: str) -> None:
    (tmp_path / "boards").mkdir(exist_ok=True)
    (tmp_path / "boards" / name).write_text(text)


def test_sockets_are_optional(tmp_path: Path) -> None:
    assert parse_socket_decls(_content(tmp_path, "instances: []\n"), _TYPES) == ({}, [])


def test_declared_sockets_keep_name_and_type(tmp_path: Path) -> None:
    content = _content(tmp_path, "sockets:\n  - {name: button_socket, type: grove}\n")
    decls, diags = parse_socket_decls(content, _TYPES)
    assert diags == []
    assert [(d.name, d.type_name) for d in decls.values()] == [("button_socket", "grove")]


def test_malformed_declarations_are_refused(tmp_path: Path) -> None:
    cases = [
        ("  - {name: a, type: grove}\n  - {name: a, type: grove}\n", "declared twice"),
        ("  - {name: a, type: groove}\n", "unknown connector type 'groove'"),
        ("  - {name: a.b, type: grove}\n", "a name consists of"),
        ("  - {name: 1st, type: grove}\n", "a name consists of"),
        ("  - {name: a}\n", "required key 'type' is missing"),
        ("  - {type: grove}\n", "required key 'name' is missing"),
    ]
    for entries, message in cases:
        _decls, diags = parse_socket_decls(_content(tmp_path, "sockets:\n" + entries), _TYPES)
        assert len(diags) == 1, entries
        assert message in diags[0].message


def test_a_rig_without_board_files_has_no_assignments(tmp_path: Path) -> None:
    assert load_board_files(str(tmp_path), _DECLS) == ({}, [], frozenset())


def test_every_board_file_is_read(tmp_path: Path) -> None:
    _board_file(tmp_path, "lotus.yml", "sockets:\n  button_socket: grove_d3\n")
    _board_file(tmp_path, "nano.yml", "sockets:\n  button_socket: grove_d15\n")
    _board_file(tmp_path, "nano.overlay", "not YAML: [")
    assignments, diags, deps = load_board_files(str(tmp_path), _DECLS)
    assert diags == []
    assert assignments["lotus"]["button_socket"].label == "grove_d3"
    assert assignments["nano"]["button_socket"].label == "grove_d15"
    assert {Path(p).name for p in deps} == {"lotus.yml", "nano.yml"}


def test_a_board_file_cannot_assign_an_undeclared_socket(tmp_path: Path) -> None:
    _board_file(tmp_path, "lotus.yml", "sockets:\n  buton_socket: grove_d3\n")
    assignments, diags, _deps = load_board_files(str(tmp_path), _DECLS)
    assert assignments == {"lotus": {}}
    assert [d.code for d in diags] == ["lang-sockets"]
    assert "sockets of the rig: button_socket" in diags[0].message


def test_a_board_file_without_sockets_is_refused(tmp_path: Path) -> None:
    _board_file(tmp_path, "lotus.yml", "button_socket: grove_d3\n")
    _assignments, diags, _deps = load_board_files(str(tmp_path), _DECLS)
    assert "required key 'sockets' is missing" in diags[0].message


def test_options_assign_several_sockets() -> None:
    decls = {**_DECLS, "led_socket": RigSocket("led_socket", "grove")}
    text = "button_socket=grove_d3:led_socket=grove_d5"
    assignments, diags = parse_socket_options(text, "starter", decls)
    assert diags == []
    assert {name: a.label for name, a in assignments.items()} == {
        "button_socket": "grove_d3",
        "led_socket": "grove_d5",
    }


def test_malformed_options_are_refused() -> None:
    cases = [
        ("button_socket", "is not of the form"),
        ("button_socket=", "is not of the form"),
        ("=grove_d3", "is not of the form"),
        ("led_socket=grove_d3", "the rig has no socket 'led_socket'"),
        ("button.gb_key.zephyr,code=1", "only the sockets of a rig can be set"),
        ("button_socket=grove_d3:button_socket=grove_d5", "is given twice"),
    ]
    for text, message in cases:
        _assignments, diags = parse_socket_options(text, "starter", _DECLS)
        assert [d.code for d in diags] == ["lang-sockets"], text
        assert message in diags[0].message


def test_options_for_a_rig_that_declares_nothing() -> None:
    _assignments, diags = parse_socket_options("socket=grove_d3", "lotus_buttons", {})
    assert "the rig declares no sockets" in diags[0].message


def _load(tmp_path: Path, variant: str | None = None) -> tuple[Rig | None, list[str]]:
    library = tmp_path / "shields"
    library.mkdir()
    rig, diags, deps = load(
        str(tmp_path / "rig.yml"),
        str(tmp_path),
        shield_dirs=[str(library)],
        variant=variant,
        types=_TYPES,
        socket_options="button_socket=grove_d5",
    )
    assert any(Path(p).name == "lotus.yml" for p in deps)
    return rig, [d.message for d in diags]


def _starter(tmp_path: Path) -> None:
    (tmp_path / "rig.yml").write_text("rig:\n  name: starter\n  variants: {list: [big]}\n")
    (tmp_path / "starter.yml").write_text(
        "sockets:\n  - {name: button_socket, type: grove}\ninstances: []\n"
    )
    _board_file(tmp_path, "lotus.yml", "sockets:\n  button_socket: grove_d3\n")


def test_load_puts_sockets_files_and_options_on_the_rig(tmp_path: Path) -> None:
    _starter(tmp_path)
    (tmp_path / "rig.yml").write_text("rig:\n  name: starter\n")
    rig, messages = _load(tmp_path)
    assert messages == []
    assert rig is not None
    assert list(rig.sockets) == ["button_socket"]
    assert rig.board_sockets["lotus"]["button_socket"].label == "grove_d3"
    assert rig.socket_options["button_socket"].label == "grove_d5"


def test_load_refuses_sockets_declared_by_a_variant(tmp_path: Path) -> None:
    _starter(tmp_path)
    (tmp_path / "starter_big.yml").write_text("sockets:\n  - {name: more, type: grove}\n")
    _rig, messages = _load(tmp_path, variant="big")
    assert ["declare all sockets in starter.yml" in m for m in messages] == [True]
