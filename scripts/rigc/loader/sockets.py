# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The sockets a rig needs, and which sockets of a board they are.

A rig may declare its sockets under names of its own (`sockets:` in the
content file), so that it does not have to know how a board calls them.
Two sources assign them to sockets of a board: one file per board in the
rig's folder (`boards/<board>.yml`), and the command line. Nothing here
sees a board: this module checks the declarations and the assignments
against each other, and `analyzer/sockets.py` looks the sockets up.
"""

from __future__ import annotations

import os
import re

from ..deps import Deps, touch, union
from ..diag import Diagnostic, error
from ..model import RIG_BOARDS_DIR, ConnectorType, RigSocket, SocketAssignment
from .documents import Val, as_mapping, as_sequence, as_text, parse_marked, require

#: No "." because that is how a socket of a carrier is named, and no ":"
#: or "=" because the command line uses them.
_NAME_RE = re.compile(r"[A-Za-z_][A-Za-z0-9_-]*")


def parse_socket_decls(
    content_v: Val, types: dict[str, ConnectorType] | None
) -> tuple[dict[str, RigSocket], list[Diagnostic]]:
    """The content file's optional `sockets:` list, by name. An entry with
    a missing key, an illegal or repeated name, or a type that is not in
    `types` is reported and left out; `types=None` skips the type check.
    Returns (sockets, diagnostics), both owned by the caller."""
    decls: dict[str, RigSocket] = {}
    diags: list[Diagnostic] = []
    sockets_v = as_mapping(content_v, "content").get("sockets")
    for item in as_sequence(sockets_v, "sockets:") if sockets_v is not None else []:
        name_v, d = require(item, "name", "socket")
        diags += d
        type_v, d = require(item, "type", "socket")
        diags += d
        if name_v is None or type_v is None:
            continue
        name = as_text(name_v, "socket: 'name'")
        type_name = as_text(type_v, f"socket '{name}': type")
        if not _NAME_RE.fullmatch(name):
            message = (
                f"socket '{name}': a name consists of letters, digits, '_' and '-', "
                "and does not start with a digit"
            )
            diags.append(error("lang-sockets", message, (name_v.src,)))
        elif name in decls:
            message = f"socket '{name}' is declared twice"
            refs = tuple(src for src in (name_v.src, decls[name].src) if src)
            diags.append(error("lang-sockets", message, refs))
        elif types is not None and type_name not in types:
            message = (
                f"socket '{name}': unknown connector type '{type_name}'\n"
                f"types: {', '.join(sorted(types))}"
            )
            diags.append(error("lang-sockets", message, (type_v.src,)))
        else:
            decls[name] = RigSocket(name=name, type_name=type_name, src=item.src)
    return decls, diags


def _unknown_name(name: str, decls: dict[str, RigSocket]) -> str:
    known = f"sockets of the rig: {', '.join(decls)}" if decls else "the rig declares no sockets"
    return f"the rig has no socket '{name}'\n{known}"


def load_board_files(
    rig_dir: str, decls: dict[str, RigSocket]
) -> tuple[dict[str, dict[str, SocketAssignment]], list[Diagnostic], Deps]:
    """Every `boards/<board>.yml` below `rig_dir`: board name -> name of a
    declared socket -> the assignment. All of them are read, not only the
    one of the board that is built, because `west rigs --boards-for` asks
    about every board, and so that a mistake in one shows up early.
    Returns (assignments, diagnostics, deps), owned by the caller."""
    assignments: dict[str, dict[str, SocketAssignment]] = {}
    diags: list[Diagnostic] = []
    deps: Deps = frozenset()
    boards_dir = os.path.join(rig_dir, RIG_BOARDS_DIR)
    if not os.path.isdir(boards_dir):
        return assignments, diags, deps
    for filename in sorted(os.listdir(boards_dir)):
        board, ext = os.path.splitext(filename)
        if ext != ".yml":
            continue
        path = os.path.join(boards_dir, filename)
        deps = union(deps, touch(path))
        sockets_v, d = require(parse_marked(path), "sockets", f"board file {path}")
        diags += d
        if sockets_v is None:
            continue
        assigned = assignments.setdefault(board, {})
        for name, label_v in as_mapping(sockets_v, "sockets:").items():
            if name not in decls:
                diags.append(error("lang-sockets", _unknown_name(name, decls), (label_v.src,)))
                continue
            label = as_text(label_v, f"socket '{name}'")
            assigned[name] = SocketAssignment(label=label, src=label_v.src)
    return assignments, diags, deps


def parse_socket_options(
    text: str, rig_name: str, decls: dict[str, RigSocket]
) -> tuple[dict[str, SocketAssignment], list[Diagnostic]]:
    """The assignments of the command line, `<name>=<socket>[:...]`, as
    they follow the name of a rig in `-DRIG=`. Returns (assignments,
    diagnostics), both owned by the caller."""
    assignments: dict[str, SocketAssignment] = {}
    diags: list[Diagnostic] = []
    for part in text.split(":"):
        name, eq, label = part.partition("=")
        problem = None
        if not eq or not name or not label:
            problem = f"'{part}' is not of the form <socket of the rig>=<socket of the board>"
        elif name not in decls:
            problem = _unknown_name(name, decls)
            if "." in name or not decls:
                problem += "\nonly the sockets of a rig can be set on the command line"
        elif name in assignments:
            problem = f"socket '{name}' is given twice"
        if problem is not None:
            diags.append(error("lang-sockets", f"-DRIG={rig_name}:{text}: {problem}"))
            continue
        assignments[name] = SocketAssignment(label=label)
    return assignments, diags
