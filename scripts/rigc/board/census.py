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
the rig builds there: GPIO position routing, CS-pool allocation, address
domains and net analysis (two modules on one pin or one timer channel, or a bus controller
on two sets of pins) all
need the board's real devicetree, which a text scan cannot see.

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
path are real; gpio_map/cs_pool stay empty/None, since a text scan cannot
resolve a ``gpio-map``'s phandle target or a binding's default. pwm_map and
adc_map are filled in by `with_channels`, which needs the connector types to
number the positions; what is real in them is which positions they route.
Its only valid consumers are `analyzer.sockets.resolve_sockets` and the
PWM/ADC check of `analyzer.gpio.collect_gpio_nets` (`_errors` below) -- ONE
implementation of each rule, never restated here. An unrouted gpio_map is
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
from collections.abc import Callable, Iterable, Iterator
from dataclasses import dataclass, field, replace
from pathlib import Path

import yaml

from ..analyzer.gpio import collect_gpio_nets
from ..analyzer.sockets import declared_socket_candidates, mating_ok, resolve_sockets
from ..diag import Diagnostic, SourceRef, has_errors
from ..dtsio import MODULE_ROOT
from ..model import (
    Board,
    BoardSocket,
    BusRef,
    ConnectorType,
    Instance,
    Rig,
    SocketAssignment,
)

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

#: A channel map's property name and cell-count property, by function.
_CHANNEL_PROPS = {
    "pwm": (
        re.compile(r"(?<![\w-])pwm-map\s*=([^;]*);"),
        re.compile(r"#pwm-cells\s*=\s*<\s*(\d+)\s*>"),
    ),
    "adc": (
        re.compile(r"(?<![\w-])io-channel-map\s*=([^;]*);"),
        re.compile(r"#io-channel-cells\s*=\s*<\s*(\d+)\s*>"),
    ),
}


@dataclass(frozen=True)
class ChannelMap:
    """A socket's pwm-map or io-channel-map as written: its cell count and,
    per row, (position, controller label). A position is still the text in
    the source, a macro or a number; `with_channels` resolves it."""

    cells: int
    rows: list[tuple[str, str]]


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
    phandle to the controller it names). `channels` holds the ChannelMap
    of each function ("pwm", "adc") the node routes."""

    labels: list[str]
    name: str
    type_name: str
    buses: list[str]
    filename: str
    line: int
    channels: dict[str, ChannelMap] = field(default_factory=dict)


def _channel_maps(body: str) -> dict[str, ChannelMap]:
    """The ChannelMap of each function `body` (a socket node's own text)
    routes. A row is `<position> <cells - 1 more> &<controller> ...`,
    however the rows are grouped into `<...>`."""
    maps = {}
    for fn, (map_re, cells_re) in _CHANNEL_PROPS.items():
        prop, cells = map_re.search(body), cells_re.search(body)
        if prop is None or cells is None:
            continue
        count = int(cells[1])
        row_re = re.compile(r"(\S+)" + r"\s+\S+" * (count - 1) + r"\s+&(\w+)")
        rows = row_re.findall(re.sub(r"[<>,]", " ", prop[1]))
        maps[fn] = ChannelMap(count, rows)
    return maps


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
            channels=_channel_maps(body),
        )


@dataclass(frozen=True)
class CensusBoard:
    """One board target and the PARTIAL Board census_board could build for
    it. `target` is what `west build -b` takes, from `board_targets`. `dir`
    is the directory this was scanned from; `census_board` (pure over text,
    no filesystem context) always leaves it None, and `census_boards` (the
    edge) fills it in. `board` is read-only to every consumer; its only
    valid use is through `boards_for` and `socket_choices` below, never a
    stand-in for a real project.Board. `channels` is each socket label's
    SocketNode.channels."""

    target: str
    dir: Path | None
    board: Board
    channels: dict[str, dict[str, ChannelMap]] = field(default_factory=dict)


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
    channels: dict[str, dict[str, ChannelMap]] = {}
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
            channels[label] = node.channels
            for alias in node.labels[1:]:
                aliases[alias] = label

    return [
        CensusBoard(
            target=target,
            dir=None,
            board=Board(name=name, sockets=sockets, aliases=aliases),
            channels=channels,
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


def _routed_positions(rows: list[tuple[str, str]], ctype: ConnectorType) -> dict[int, str]:
    """`rows` as position index -> controller label. A header's position
    names come without the prefix of their type ("SIG0" for GROVE_SIG0), so a
    macro matches the longest name it ends in. If any row does not resolve
    (an expression, a macro of another header), EVERY position counts as
    routed: a guess must not rule a board out."""
    routed: dict[int, str] = {}
    for token, controller in rows:
        if token.isdecimal():
            routed[int(token)] = controller
            continue
        names = [
            (len(name), index)
            for index, name in ctype.index2name.items()
            if token == name or token.endswith(f"_{name}")
        ]
        if not names:
            return dict.fromkeys(ctype.index2name, controller)
        routed[max(names)[1]] = controller
    return routed


def with_channels(candidate: CensusBoard, types: dict[str, ConnectorType]) -> Board:
    """`candidate.board` with each socket's pwm_map/adc_map and their cell
    counts filled in from `candidate.channels`. The channel numbers are
    placeholders (0): only which positions are routed is asked of them. A
    socket of a type not in `types` is left as it is. Returns a new Board."""
    sockets = {}
    for label, socket in candidate.board.sockets.items():
        ctype = types.get(socket.type_name)
        if ctype is None:
            sockets[label] = socket
            continue
        maps = {}
        for fn, channel_map in candidate.channels.get(label, {}).items():
            routed = _routed_positions(channel_map.rows, ctype)
            maps[fn] = ({pos: (ctrl, 0) for pos, ctrl in routed.items()}, channel_map.cells)
        pwm_map, pwm_cells = maps.get("pwm", ({}, None))
        adc_map, adc_cells = maps.get("adc", ({}, None))
        sockets[label] = replace(
            socket, pwm_map=pwm_map, pwm_cells=pwm_cells, adc_map=adc_map, adc_cells=adc_cells
        )
    return replace(candidate.board, sockets=sockets)


def _errors(rig: Rig, board: Board, types: dict[str, ConnectorType]) -> list[Diagnostic]:
    """What rules `rig` out on `board`, by the analyzer's own passes: every
    error of `resolve_sockets`, then from `collect_gpio_nets` only
    `phys-function` (a PWM or ADC position the socket does not route). Its
    other findings do not depend on the board or need its real devicetree."""
    resolution, diags = resolve_sockets(rig, board, types)
    _nets, net_diags = collect_gpio_nets(rig, resolution.sockets, types)
    diags = diags + [d for d in net_diags if d.code == "phys-function"]
    return [d for d in diags if has_errors([d])]


@dataclass(frozen=True)
class BoardVerdict:
    """One census board's conformance verdict against a rig. `conforms`
    is "`_errors` found nothing" -- mating, bus-subset, alias-aware
    resolution, stackability and PWM/ADC routing, all through the
    analyzer's rules, never restated here. `diags` is kept, not discarded, at no cost now: a
    later "why not this board" affordance (--explain) and any
    --boards-for diagnostic surface both want it."""

    target: str
    conforms: bool
    diags: list[Diagnostic] = field(default_factory=list)


def boards_for(
    rig: Rig, types: dict[str, ConnectorType], boards: list[CensusBoard]
) -> list[BoardVerdict]:
    """Runs `_errors` against `with_channels(cb, types)` for every `cb` in
    `boards` -- pure over its arguments (rig, types and every
    CensusBoard.board are read-only to this call). Returns one
    BoardVerdict per candidate, in `boards`' own order; the caller owns
    the list.

    This answers the query bounded in this module's own docstring: a
    conforming board satisfies mating + bus-subset exposure + alias-aware
    reference resolution + stackability + PWM/ADC routing against `rig`'s socket
    requirements -- never a promise the rig actually BUILDS there."""
    verdicts = []
    for cb in boards:
        diags = _errors(rig, with_channels(cb, types), types)
        verdicts.append(BoardVerdict(target=cb.target, conforms=not diags, diags=diags))
    return verdicts


@dataclass(frozen=True)
class SocketChoice:
    """A plug of `rig` that names no socket, or a socket that `rig`
    declares, on a board where several fit. `option` is how a `-DRIG=`
    target spells it: "socket" or "socket.<slot>" for a plug, the name of a
    declared socket (then `instance` is empty). `sockets` are the labels to
    choose from, in the board's order."""

    instance: str
    option: str
    sockets: list[str]


def socket_choices(
    rig: Rig, types: dict[str, ConnectorType], candidate: CensusBoard
) -> list[SocketChoice]:
    """What `rig` still has to say to fit `candidate`: one SocketChoice per
    plug or declared socket that is ambiguous there. Empty when nothing is ambiguous,
    and also when naming sockets would not help, because the board fails
    for another reason or a plug has no socket that suits it.

    A socket is offered when naming it, and it alone, clears an error and
    adds none (`_errors` decides, as in `boards_for`). Several open
    plugs are therefore each looked at on their own: two of them may be
    offered the same socket. Pure over its arguments."""

    board = with_channels(candidate, types)
    bare = _errors(rig, board, types)
    choices = []

    def suitable_sockets(labels: list[str], assign: Callable[[str], Rig]) -> tuple[list[str], int]:
        """The `labels` that help, and how many errors such a label clears."""
        suitable, cleared = [], 0
        for label in labels:
            left = _errors(assign(label), board, types)
            if len(left) < len(bare) and all(d in bare for d in left):
                suitable.append(label)
                cleared = len(bare) - len(left)
        return suitable, cleared

    cleared_total = 0
    used = {ref for inst in rig.instances for ref in inst.sockets.values()}
    for decl in rig.sockets.values():
        candidates = declared_socket_candidates(rig, board, decl)
        if decl.name not in used or len(candidates) < 2:
            continue

        def assign_declared(label: str, name: str = decl.name) -> Rig:
            options = {**rig.socket_options, name: SocketAssignment(label)}
            return replace(rig, socket_options=options)

        suitable, cleared = suitable_sockets(candidates, assign_declared)
        if not suitable:
            return []
        cleared_total += cleared
        choices.append(SocketChoice("", decl.name, suitable))
    for index, inst in enumerate(rig.instances):
        for slot, plug_type in inst.shield.plugs.items():
            mating = [
                label
                for label, socket in board.sockets.items()
                if mating_ok(plug_type, socket.type_name)
            ]
            if inst.sockets.get(slot) is not None or len(mating) < 2:
                continue

            def assign_plug(
                label: str, index: int = index, inst: Instance = inst, slot: str = slot
            ) -> Rig:
                instances = list(rig.instances)
                instances[index] = replace(inst, sockets={**inst.sockets, slot: label})
                return replace(rig, instances=instances)

            suitable, cleared = suitable_sockets(mating, assign_plug)
            if not suitable:
                return []
            cleared_total += cleared
            option = "socket" if len(inst.shield.plugs) == 1 else f"socket.{slot}"
            choices.append(SocketChoice(inst.name, option, suitable))
    return choices if cleared_total == len(bare) else []
