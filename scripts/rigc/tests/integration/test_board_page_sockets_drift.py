# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The documentation lists exactly the Grove sockets the boards declare.

Every board with a ``grove_sockets.dtsi`` has a hand-written "Grove Sockets"
table in ``doc/index.rst``. A socket added, renamed or removed in the
devicetree must show up there too, or a reader is given a name that
``-DRIG=...:socket=`` refuses.

The overview page of all boards with typed sockets (``reference/boards.rst``)
is held to the same rule: every build target ``west rigs --boards-for`` can
answer, with the number of its sockets.

On a board page only the names are compared. Pins and functions are not: the page shows them
for people, in another form than the devicetree.
"""

from __future__ import annotations

import re
from pathlib import Path

import pytest
from harness import REPO_ROOT
from rigc.board.census import census_boards, scan_socket_nodes

SOCKET_FILES = sorted((REPO_ROOT / "boards").glob("*/*/grove_sockets.dtsi"))

#: The first cell of a table row holding one inline literal: a socket's name.
_ROW_RE = re.compile(r"^   \* - ``(\w+)``$", re.M)

OVERVIEW = REPO_ROOT / "doc" / "bridle" / "rigs4zephyr" / "reference" / "boards.rst"

#: A row of the overview table: board label, build targets, socket count and
#: the board whose "Grove Sockets" section the count links to.
_OVERVIEW_ROW_RE = re.compile(
    r"^   \* - :ref:`(?P<board>\w+)`\n"
    r"     - (?P<targets>.+(?:\n       .+)*)\n"
    r"     - :ref:`(?P<count>\d+) Grove <(?P<link>\w+)_grove_sockets>`$",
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


def test_the_overview_page_lists_every_board_with_sockets():
    documented = [
        (target, int(row["count"]), row["link"])
        for row in _OVERVIEW_ROW_RE.finditer(OVERVIEW.read_text())
        for target in re.findall(r"``(\S+)``", row["targets"])
    ]
    declared = [
        (cb.target, len(cb.board.sockets), cb.board.name) for cb in census_boards([str(REPO_ROOT)])
    ]
    assert documented == declared
