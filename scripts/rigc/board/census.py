# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""A text-only census of boards with typed sockets, and the query it answers:
`west rigs --boards-for <target>`.

This module is namespace-agnostic and stays that way: `boards_for` takes a
loaded `Rig`, so whether the caller got that Rig from a persisted rig.yml
or from a promoted shield's synthesized pair is settled entirely in
rigs.py before anything here runs. Nothing below needs to learn the
difference.

**The claim, bounded**: reading a board's REAL devicetree
needs cpp + edtlib + a BuildRecipe -- a real per-board read costs a real
cmake configure per candidate. That is not a query. So this module censuses
board SOURCES instead
(``*.dts``/``*.dtsi`` text, regex, no dtlib) and answers a narrower, cheaper
question: which boards' typed sockets satisfy a rig's socket requirements
-- reference resolution (defining label or conventional alias), connector-
type mating, bus subset exposure, and stackability. It is NOT a promise
the rig builds there: GPIO position routing, PWM and ADC channels, CS-pool
allocation, address domains and net analysis all need the board's real
devicetree, which a text scan cannot see.

**Which boards**: a board that declares sockets in its own devicetree
(board.yml `name:`), and a board rig-extension that adds them to a board
kept elsewhere (`extend:`). Both only when the socket nodes are written in a
*.dts/*.dtsi beside the board.yml: an `#include` from another directory is
not followed.

**The dash trap**: `compatible = "socket,<type>"` names the
type with dashes (e.g. "arduino-r3") -- project.py's own
`_project_socket` keeps them, since the value feeds `mating_ok` against
`shield.plugs`, which is the identical dashed spelling. This module's
census keeps the SAME dashed form for exactly that reason. A caller
wanting the label-CONVENTION check (does a socket carry a label matching
its type, "<type>" or "<type>_<silkscreen>") underscores it there, once,
for that one comparison only -- never here, and never by mutating a
CensusBoard's type_name in place.

**The partial Board** this census can build: only label,
type_name, buses (membership, not target -- see `census_board`), src and
path are real; gpio_map/pwm_map/adc_map/cs_pool stay empty/None, since a
text scan cannot resolve a ``*-map``'s phandle target or a binding's default.
Its only valid consumer is `analyzer.sockets.resolve_sockets`, which is
exactly what `boards_for` runs -- ONE implementation of the mating/subset/
alias/stackability rule, never restated here. An unrouted gpio_map is
harmless for that rule (`compose_socket` treats an unrouted parent
position as socket-local); bus pass-through still checks, which is the
part that matters. `resolve_sockets`'s stackability sweep indexes
`types[type_name]`, reachable only once a shield has already mated the
socket (so its type is known-valid) -- no `KeyError` is reachable here,
and this module does not "defend" against one with a silent `.get`.

**`--rigs-for` is deliberately NOT implemented**: the
inverse query -- which rigs a given board satisfies -- is the same census
read backwards, but needs every rig loaded, and it is not on the critical
path this slice serves. Noted here as the considered non-implementation,
not an oversight.

**Known limitation, not a bug**: a rig that declares its
board PER VARIANT with a `sockets:` map (`ard_datalogger`) loads its
instances with that variant's board-specific socket labels baked in
(`nucleo_ard` for the default `nucleo` variant) -- so `--boards-for
ard_datalogger` answers nucleo alone, and `--boards-for ard_datalogger/
frdm` answers frdm alone. That is CORRECT under today's coordinate (the
rig's content already commits to one board's labels); it is exactly the
portability gap that content migration to conventional labels and strict
board/rig symmetry exist to open up."""

from __future__ import annotations

import glob
import os
import re
from collections.abc import Iterable, Iterator
from dataclasses import dataclass, field, replace
from pathlib import Path

import yaml

from ..analyzer.sockets import mating_ok, resolve_sockets
from ..diag import Diagnostic, SourceRef, has_errors
from ..dtsio import MODULE_ROOT
from ..model import Board, BoardSocket, BusRef, ConnectorType, Rig

#: compatible = "socket,<bus>[-<role>]" property name pattern -> the
#: QUALIFIED bus name (kind, or kind-role) resolve_sockets keys
#: BoardSocket.buses by. Mirrors project.py's own `_BUS_PROP_RE` (kept
#: as a separate copy: this module reads raw text, project.py reads an
#: already-built edtlib.EDT -- two different inputs to the same fact, not
#: one shared value to import). Anchored on `\s*=` immediately after the
#: qualified name so a "-cs-pool" property (e.g. "socket,spi-sensors-
#: cs-pool") is never mistaken for a bus: its own trailing "-cs-pool"
#: leaves no "=" adjacent to any qualified-name-length match.
_BUS_PROP_RE = re.compile(r'\bsocket,((?:i2c|spi|uart)(?:-\w+)?)\s*=')

#: The opening of a labelled node; `_own_text` finds where it ends. It
#: tolerates a fragment referencing a node its own file never defines
#: (lotus's `adc0: &adc {};`, which this pattern simply never matches: the
#: `&`), so this never needs a real dtlib parse.
_NODE_OPEN_RE = re.compile(r"(?P<labels>(?:\w+\s*:\s*)+)(?P<name>[\w,.+-]+(?:@[\w,.+-]+)?)\s*\{")
_COMMENT_OR_STRING_RE = re.compile(r'"(?:\\.|[^"\\])*"|/\*.*?\*/|//[^\n]*', re.S)
_COMPAT_RE = re.compile(r'compatible\s*=\s*"socket,([\w-]+)"')


@dataclass(frozen=True)
class SocketNode:
    """One socket,*-compatible node, scanned from board .dts/
    .dtsi TEXT. `labels` is every label the node declares, in declaration
    order (labels[0] is the DEFINING one, the rest are aliases -- the same
    split project.project_edt makes off a real edtlib.Node). `name` is
    the node's own name (not a label): the DT path this node projects to
    is "/" + name. `type_name` is the DASHED form straight off
    `compatible = "socket,<type>"` (the dash trap above). `buses` is which
    QUALIFIED bus names (kind, or kind-role) the node's text declares --
    MEMBERSHIP only, never a resolved target (a text scan cannot follow a
    phandle to the controller it names)."""

    labels: list[str]
    name: str
    type_name: str
    buses: list[str]
    filename: str
    line: int


def _blank(text: str) -> str:
    """`text` as spaces, newlines kept: offsets and line numbers survive."""
    return re.sub(r"[^\n]", " ", text)


def _own_text(text: str, braces: str, start: int) -> str | None:
    """The part of `text` belonging to the node whose body starts at
    `start` itself, its child nodes left out. `braces` is `text` with its
    strings blanked, so every brace in it is structure. None when the body
    never closes."""
    depth, own, since = 1, [], start
    for m in re.compile(r"[{}]").finditer(braces, start):
        if m.group() == "{":
            if depth == 1:
                own.append(text[since : m.start()])
            depth += 1
            continue
        depth -= 1
        if depth == 0:
            own.append(text[since : m.start()])
            return "".join(own)
        if depth == 1:
            since = m.end()
    return None


def scan_socket_nodes(filename: str, text: str) -> Iterator[SocketNode]:
    """Every socket,*-compatible node `text` (one *.dts/*.dtsi fragment's
    full contents, `filename` its path for source anchors only) declares.
    Pure over its two string arguments. Shared by `census_board` (the
    production census this module exists to provide) and
    `tests/unit/test_board_project.py`'s conventional-label lint (which
    underscores `type_name` itself, for that one label-comparison, never
    here) -- ONE scanner for the node shape, never a second regex
    restating it."""
    text = _COMMENT_OR_STRING_RE.sub(
        lambda m: m.group() if m.group().startswith('"') else _blank(m.group()), text
    )
    braces = _COMMENT_OR_STRING_RE.sub(lambda m: _blank(m.group()), text)
    for m in _NODE_OPEN_RE.finditer(braces):
        body = _own_text(text, braces, m.end())
        compat = _COMPAT_RE.search(body) if body is not None else None
        if body is None or compat is None:
            continue
        labels = [lbl.strip() for lbl in m.group("labels").split(":") if lbl.strip()]
        buses = [bm.group(1) for bm in _BUS_PROP_RE.finditer(body)]
        line = text.count("\n", 0, m.start()) + 1
        yield SocketNode(
            labels=labels,
            name=m.group("name"),
            type_name=compat.group(1),
            buses=buses,
            filename=filename,
            line=line,
        )


@dataclass(frozen=True)
class CensusBoard:
    """One board target and the PARTIAL Board census_board could build for
    it. `target` is what `west build -b` takes, from `board_targets`. `dir`
    is the directory this was scanned from; `census_board` (pure over text,
    no filesystem context) always leaves it None, and `census_boards` (the
    edge) fills it in. `board` is read-only to every consumer; its only
    valid use is `analyzer.sockets.resolve_sockets` (via `boards_for`
    below), never a stand-in for a real project.Board."""

    target: str
    dir: Path | None
    board: Board


#: `identifier: <board>[@<revision>][/<qualifiers>]` in a board's twister
#: file (`<board>*.yaml` beside its board.yml).
_IDENTIFIER_RE = re.compile(
    r"""^identifier:\s*["']?(?P<name>[\w-]+)(?:@[\w.-]+)?(?P<qualifiers>(?:/[\w-]+)*)""", re.M
)


def board_targets(board_yml_text: str, twister_texts: Iterable[str] = ()) -> list[tuple[str, str]]:
    """The targets one board.yml's raw YAML declares, as (board name,
    target) pairs in declaration order. Pure over its text arguments;
    `twister_texts` are the contents of the *.yaml files beside it.

    A board rig-extension: `<extend>/<qualifier>/<variant name>`, JOINED
    from the declared parts -- never parsed off a directory name. A variant
    missing `name`/`qualifier` contributes no target.

    A native board: whatever its twister files identify, since board.yml
    alone does not name the CPU clusters of a multi-core SoC. The revision
    is dropped (sockets are not censused per revision), and an identifier
    written without qualifiers gets the board's SoC when there is only one.
    Without any identifier it is `<name>/<soc>` for each SoC.

    A board.yml with none of this yields no target. That is a considered
    SKIP, never an error."""
    doc = yaml.safe_load(board_yml_text) or {}
    identified = [m for text in twister_texts for m in _IDENTIFIER_RE.finditer(text)]
    targets: list[tuple[str, str]] = []
    for block in doc.get("boards") or [doc.get("board") or {}]:
        extend = block.get("extend")
        if extend:
            for variant in block.get("variants") or []:
                if not isinstance(variant, dict):
                    continue
                name, qualifier = variant.get("name"), variant.get("qualifier")
                if name is not None and qualifier is not None:
                    targets.append((extend, f"{extend}/{qualifier}/{name}"))
            continue
        name = block.get("name")
        if not name:
            continue
        socs = [f"/{soc['name']}" for soc in block.get("socs") or []]
        only_soc = socs[0] if len(socs) == 1 else ""
        qualifiers = [m["qualifiers"] or only_soc for m in identified if m["name"] == name]
        targets += [(name, name + q) for q in dict.fromkeys(qualifiers or socs)]
    return targets


def census_board(
    board_yml_text: str,
    fragments: list[tuple[str, str]],
    twister_texts: Iterable[str] = (),
) -> list[CensusBoard]:
    """Pure over text values: `board_yml_text` is one
    board.yml's raw YAML; `fragments` is [(filename, text), ...] for every
    *.dts/*.dtsi the caller found directly beside it, `twister_texts` the
    contents of the *.yaml files there (census_boards' own job -- this
    function never touches a filesystem).

    Targets come from `board_targets` above, including its skip rule: a
    board.yml naming no constructible target returns an empty list.

    Every socket,* node scan_socket_nodes finds across ALL fragments
    builds ONE socket set shared by every target of the directory:
    Board.sockets keyed by each node's defining
    label (labels[0]), Board.aliases carrying every additional label --
    the identical split project.project_edt makes off a real EDT.

    Returns one CensusBoard per target, ALL sharing
    that one socket set, each with `dir=None` (this function has no
    filesystem context to fill it with). The caller owns the list and
    every Board it holds; nothing here is shared with another call's
    result."""
    targets = board_targets(board_yml_text, twister_texts)
    if not targets:
        return []

    sockets: dict[str, BoardSocket] = {}
    aliases: dict[str, str] = {}
    for filename, text in fragments:
        for node in scan_socket_nodes(filename, text):
            label = node.labels[0]
            # buses: MEMBERSHIP only (see SocketNode's own docstring) --
            # the BusRef value is a placeholder, since resolve_sockets'
            # subset check (analyzer/sockets.py's subset_gaps) tests dict
            # KEY presence alone; a synthesized carrier composition that
            # passes one of these buses through simply carries the same
            # placeholder forward, never inspecting it further.
            buses = {kind: BusRef(label="", path="") for kind in node.buses}
            sockets[label] = BoardSocket(
                label=label,
                path=f"/{node.name}",
                type_name=node.type_name,
                gpio_map={},
                buses=buses,
                src=SourceRef(node.filename, node.line, label),
            )
            for alias in node.labels[1:]:
                aliases[alias] = label

    return [
        CensusBoard(
            target=target, dir=None, board=Board(name=name, sockets=sockets, aliases=aliases)
        )
        for name, target in targets
    ]


def census_boards(board_roots: list[str] | None = None) -> list[CensusBoard]:
    """The edge: globs `<root>/boards/**/board.yml` for
    every root in `board_roots` (default: [MODULE_ROOT], this module's own
    tree), reads every *.dts/*.dtsi directly beside it -- NOT recursive: a
    board keeps its socket fragment(s) beside its own board.yml, never in a
    subdirectory -- and delegates all parsing to `census_board`, the only
    pure logic in this module.

    A real workspace's board roots hold ~1200 board.yml files with ~3800
    .dts/.dtsi files beside them, almost none of which declare a socket. So
    a plain substring test on the fragments (~0.1 s for all of them) runs
    FIRST, and only a board that passes it has any YAML parsed.

    Returns every CensusBoard census_board built, across every matched
    board.yml, sorted by target; the caller owns the list."""
    roots = board_roots if board_roots is not None else [MODULE_ROOT]
    out: list[CensusBoard] = []
    for root in roots:
        pattern = os.path.join(str(root), "boards", "**", "board.yml")
        for board_yml in sorted(glob.glob(pattern, recursive=True)):
            board_dir = Path(board_yml).parent
            fragments = [
                (str(path), path.read_text(encoding="utf-8"))
                for suffix in ("*.dts", "*.dtsi")
                for path in sorted(board_dir.glob(suffix))
            ]
            if not any('"socket,' in text for _filename, text in fragments):
                continue
            twister_texts = [
                path.read_text(encoding="utf-8") for path in sorted(board_dir.glob("*.yaml"))
            ]
            board_yml_text = Path(board_yml).read_text(encoding="utf-8")
            for cb in census_board(board_yml_text, fragments, twister_texts):
                out.append(replace(cb, dir=board_dir))
    return sorted(out, key=lambda cb: cb.target)


@dataclass(frozen=True)
class BoardVerdict:
    """One census board's conformance verdict against a rig. `conforms`
    is `not has_errors(diags)` over `analyzer.sockets.resolve_sockets`'s
    own run against this board -- mating, bus-subset, alias-aware
    resolution and stackability, all through that ONE rule, never
    restated here. `diags` is kept, not discarded, at no cost now: a
    later "why not this board" affordance (--explain) and any
    --boards-for diagnostic surface both want it."""

    target: str
    conforms: bool
    diags: list[Diagnostic] = field(default_factory=list)


def boards_for(
    rig: Rig, types: dict[str, ConnectorType], boards: list[CensusBoard]
) -> list[BoardVerdict]:
    """Runs `resolve_sockets(rig, cb.board, types)` for every `cb` in
    `boards` -- pure over its arguments (rig, types and every
    CensusBoard.board are read-only to this call). Returns one
    BoardVerdict per candidate, in `boards`' own order; the caller owns
    the list.

    This answers the query bounded in this module's own docstring: a
    conforming board satisfies mating + bus-subset exposure + alias-aware
    reference resolution + stackability against `rig`'s socket
    requirements -- never a promise the rig actually BUILDS there."""
    verdicts = []
    for cb in boards:
        _resolution, diags = resolve_sockets(rig, cb.board, types)
        verdicts.append(BoardVerdict(target=cb.target, conforms=not has_errors(diags), diags=diags))
    return verdicts


@dataclass(frozen=True)
class SocketChoice:
    """A plug of `rig` that names no socket, on a board where several mate
    it. `option` is how a promotion target spells the plug ("socket", or
    "socket.<slot>" for a shield with several). `sockets` are the labels it
    could name, in the board's order."""

    instance: str
    option: str
    sockets: list[str]


def socket_choices(
    rig: Rig, types: dict[str, ConnectorType], candidate: CensusBoard
) -> list[SocketChoice]:
    """What `rig` still has to say to fit `candidate`: one SocketChoice per
    plug whose socket is ambiguous there. Empty when nothing is ambiguous,
    and also when naming sockets would not help, because the board fails
    for another reason or a plug has no socket that suits it.

    A socket is offered when naming it, and it alone, clears an error and
    adds none (`resolve_sockets` decides, as in `boards_for`). Several open
    plugs are therefore each looked at on their own: two of them may be
    offered the same socket. Pure over its arguments."""

    def errors(attempt: Rig) -> list[Diagnostic]:
        _resolution, diags = resolve_sockets(attempt, candidate.board, types)
        return [d for d in diags if has_errors([d])]

    bare = errors(rig)
    choices = []
    for index, inst in enumerate(rig.instances):
        for slot, plug_type in inst.shield.plugs.items():
            mating = [
                label
                for label, socket in candidate.board.sockets.items()
                if mating_ok(plug_type, socket.type_name)
            ]
            if inst.sockets.get(slot) is not None or len(mating) < 2:
                continue
            suitable = []
            for label in mating:
                instances = list(rig.instances)
                instances[index] = replace(inst, sockets={**inst.sockets, slot: label})
                left = errors(replace(rig, instances=instances))
                if len(left) < len(bare) and all(d in bare for d in left):
                    suitable.append(label)
            if not suitable:
                return []
            option = "socket" if len(inst.shield.plugs) == 1 else f"socket.{slot}"
            choices.append(SocketChoice(inst.name, option, suitable))
    return choices if len(choices) == len(bare) else []
