# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""A board page lists exactly the Grove sockets the board declares.

Every board with a ``grove_sockets.dtsi`` has a hand-written "Grove Sockets"
table in ``doc/index.rst``. A socket added, renamed or removed in the
devicetree must show up there too, or a reader is given a name that
``-DRIG=...:socket=`` refuses.

Only the names are compared. Pins and functions are not: the page shows them
for people, in another form than the devicetree.
"""

from __future__ import annotations

import re
from pathlib import Path

import pytest
from harness import REPO_ROOT
from rigc.board.census import scan_socket_nodes

SOCKET_FILES = sorted((REPO_ROOT / "boards").glob("*/*/grove_sockets.dtsi"))

#: The first cell of a table row holding one inline literal: a socket's name.
_ROW_RE = re.compile(r"^   \* - ``(\w+)``$", re.M)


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
