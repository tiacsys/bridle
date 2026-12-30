# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The documentation lists exactly the sockets the boards declare.

Every board with a ``grove_sockets.dtsi`` has a hand-written "Grove Sockets"
table in ``doc/index.rst``. A socket added, renamed or removed in the
devicetree must show up there too, or a reader is given a name that
``-DRIG=...:socket=`` refuses.

The overview page of all boards with typed sockets (``reference/boards.rst``)
is held to the same rule: every build target ``west rigs --boards-for`` can
answer, with the type and the number of its sockets.

A board with an ``arduino_r3_socket.dtsi`` has an "Arduino Socket" section that
names the socket, one with a ``rpipico_r3_socket.dtsi`` a "Pico Socket"
section, and one with a ``xiao_socket.dtsi`` a "XIAO Socket" section.

On a board page only the names are compared. Pins and functions are not: the page shows them
for people, in another form than the devicetree.
"""

from __future__ import annotations

import re
from collections import Counter
from pathlib import Path

import pytest
from harness import REPO_ROOT
from rigc.board.census import census_boards, scan_socket_nodes

SOCKET_FILES = sorted((REPO_ROOT / "boards").glob("*/*/grove_sockets.dtsi"))

#: Connector types by their name on the overview page.
TYPES = {"Grove": "grove", "Arduino": "arduino-r3", "Pico": "rpipico-r3", "XIAO": "xiao"}

#: The first cell of a table row holding one inline literal: a socket's name.
_ROW_RE = re.compile(r"^   \* - ``(\w+)``$", re.M)

OVERVIEW = REPO_ROOT / "doc" / "bridle" / "rigs4zephyr" / "reference" / "boards.rst"

#: A row of the overview table: board label, build targets, socket count and
#: type, and the board whose section on its sockets the count links to.
_OVERVIEW_ROW_RE = re.compile(
    r"^   \* - :ref:`(?P<board>[\w-]+)`\n"
    r"     - (?P<targets>.+(?:\n       .+)*)\n"
    r"     - :ref:`(?P<count>\d+) (?P<name>Grove|Arduino|Pico|XIAO) "
    r"<(?P<link>\w+)_(?:grove_sockets|arduino_socket|pico_socket|xiao_socket)>`$",
    re.M,
)


def _section(page: str) -> str:
    """The "Grove Sockets" section of `page`, up to its first command."""
    _, found, rest = page.partition("\nGrove Sockets\n-------------\n")
    assert found, "the board page has no 'Grove Sockets' section"
    return rest.partition(".. zephyr-app-commands::")[0]


def test_there_are_boards_to_check():
    assert SOCKET_FILES


@pytest.mark.parametrize("dtsi", SOCKET_FILES, ids=lambda path: path.parent.name)
def test_board_page_lists_the_declared_sockets(dtsi: Path):
    declared = [node.labels[0] for node in scan_socket_nodes(str(dtsi), dtsi.read_text())]
    documented = _ROW_RE.findall(_section((dtsi.parent / "doc" / "index.rst").read_text()))
    assert documented == declared


@pytest.mark.parametrize(
    "name, connector", [("Arduino", "arduino_r3"), ("Pico", "rpipico_r3"), ("XIAO", "xiao")]
)
def test_board_page_names_the_socket_of_its_header(name: str, connector: str):
    files = sorted((REPO_ROOT / "boards").glob(f"*/*/{connector}_socket.dtsi"))
    assert files
    for dtsi in files:
        declared = [node.labels[0] for node in scan_socket_nodes(str(dtsi), dtsi.read_text())]
        page = (dtsi.parent / "doc" / "index.rst").read_text()
        title = f"{name} Socket"
        _, found, section = page.partition(f"\n{title}\n{'*' * len(title)}\n")
        assert found, f"{dtsi.parent.name}: no '{title}' section"
        assert declared and all(f"``{label}``" in section for label in declared)


def test_the_overview_page_lists_every_board_with_sockets():
    documented = [
        (target, {TYPES[row["name"]]: int(row["count"])}, row["link"])
        for row in _OVERVIEW_ROW_RE.finditer(OVERVIEW.read_text())
        for target in re.findall(r"``(\S+)``", row["targets"])
    ]
    declared = [
        (cb.target, Counter(s.type_name for s in cb.board.sockets.values()), cb.board.name)
        for cb in census_boards([str(REPO_ROOT)])
    ]
    assert documented == declared
