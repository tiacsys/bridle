# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Mating and socket resolution, with carrier/mux composition,
value-shaped throughout: `resolve_sockets` returns the instance->slot->
BoardSocket map plus every mux-channel scope entry composition creates,
alongside its diagnostics -- no mutable accumulator, no `diags` side
channel.

Two pieces are pulled out as PURE value functions on their own:

  mating_ok / subset_gaps  -- plug-type-vs-socket-type and needed-vs-offered
                              bus decisions, each a one-line predicate over
                              plain strings/sets.
  compose_socket           -- (parent socket, exposure) -> synthesized
                              socket + scope entries, over PLAIN
                              ExposedSocket/BoardSocket values -- no
                              Instance/Rig/Shield needed to call it.

`resolve_sockets` is the pass: it walks `rig.instances`, recursing through
carrier chains (stack-guarded against cycles, memoizing into the returned
map as it goes), and folds in the stackability check once every instance's
socket is known. Skip-don't-abort is structural here: an instance whose
socket never resolves is simply absent from the returned map, and every
later pass already skips a missing entry rather than aborting.
"""

from __future__ import annotations

import logging
import re
from collections.abc import Iterable
from dataclasses import dataclass, field, replace

from ..buskind import bus_kind_of, is_bus_kind
from ..diag import Diagnostic, SourceRef, error
from ..model import (
    RIG_BOARDS_DIR,
    Board,
    BoardSocket,
    BusRef,
    ConnectorType,
    ExposedSocket,
    Instance,
    MissingBus,
    Rig,
    RigSocket,
    SocketAssignment,
)

log = logging.getLogger(__name__)

#: One mux-channel scope this rig's composition created: scope PATH (the
#: composing instance's own socket reference string) -> (mux root label,
#: channel index).
ScopeEntry = tuple[str, tuple[str, int]]


@dataclass
class SocketResolution:
    # instance name -> slot name -> resolved socket: a slot absent from
    # the inner map never resolved. A shield with one plug has one
    # entry, keyed by that plug's name. Consumed ONLY through
    # analyzer/socketmap.py's accessor family -- this pass, and this
    # module's own `resolve_sockets`, are the sole exception (they
    # BUILD the map).
    sockets: dict[str, dict[str, BoardSocket]] = field(default_factory=dict)
    scopes: dict[str, tuple[str, int]] = field(default_factory=dict)


def mating_ok(plug_type: str, socket_type: str) -> bool:
    """A shield's plug type must equal the socket's own connector
    type -- the mating decision as a pure value function."""
    return plug_type == socket_type


def subset_gaps(needed: set[str], offered: Iterable[str]) -> list[str]:
    """Which of the buses a shield's devices actually use are NOT
    among the buses the socket exposes -- subset exposure is declared by
    ABSENCE (a socket offering no socket,uart rejects a uart-needing plug).
    Sorted so a caller renders a stable, deterministic list."""
    return sorted(needed - set(offered))


def _bus_on_wires(
    kind: str,
    exposed: ExposedSocket,
    slot: str,
    parent: BoardSocket,
    types: dict[str, ConnectorType],
) -> tuple[bool, str | None]:
    """Which bus of `parent` the wires of the exposed socket's bus `kind` lead
    to. Returns (decided, name). Undecided unless the parent's type has role
    names for this kind and says where these buses run, and all wires of the
    exposed bus go to this slot. Decided without a name: the wires lead to
    pins on which the parent's type has no such bus. The order of the wires is
    not checked, because connector types list the signals in different orders."""
    parent_type, exposed_type = types.get(parent.type_name), types.get(exposed.type_name)
    if parent_type is None or exposed_type is None:
        return False, None
    bus_kind = bus_kind_of(kind) or kind
    named = {
        name: set(positions)
        for name, positions in parent_type.bus_positions.items()
        if name != bus_kind and is_bus_kind(name, bus_kind)
    }
    rows = [exposed.gpio_map.get(p) for p in exposed_type.bus_positions.get(kind, [])]
    if not named or not rows or any(row is None or row[0] != slot for row in rows):
        return False, None
    wires = {row[1] for row in rows if row is not None}
    return True, next((name for name, positions in named.items() if positions == wires), None)


def _compose_buses(
    socket_label: str,
    carrier_name: str,
    exposed: ExposedSocket,
    parents: dict[str, BoardSocket],
    inst_src: SourceRef | None,
    is_plural: bool,
    types: dict[str, ConnectorType],
) -> tuple[dict[str, BusRef], dict[str, MissingBus], list[Diagnostic], list[ScopeEntry]]:
    """The bus half of `compose_socket`'s composition, lifted out: a
    pass-through bus resolves through the named parent's controller of
    the same KIND, never an exact-name match. If the parent's type has several
    buses of that kind, the wires decide (_bus_on_wires). If the parent has none, the
    bus is left out and recorded as in BoardSocket.missing_buses, because a
    carrier may offer more than the board it is on. A scope-creating bus
    synthesizes a new `BusRef` rooted at this carrier instance and
    records the scope entry the caller must fold into the pass's own
    scope map. Pure over its arguments, exactly like `compose_socket`
    itself."""
    diags: list[Diagnostic] = []
    scope_entries: list[ScopeEntry] = []
    buses: dict[str, BusRef] = {}
    missing: dict[str, MissingBus] = {}
    for kind, marker in exposed.buses.items():
        if marker[0] == "plug":  # pass-through
            slot = marker[1]
            parent = parents[slot]
            kind_query = bus_kind_of(kind) or kind
            # Missing ones count too: which bus is meant must not depend on
            # what the board lacks.
            candidates = sorted(
                b for b in {**parent.buses, **parent.missing_buses} if is_bus_kind(b, kind_query)
            )
            decided, on_wires = _bus_on_wires(kind, exposed, slot, parent, types)
            if decided:
                candidates = [on_wires] if on_wires in candidates else []
            offered = [b for b in candidates if b in parent.buses]
            slot_note = f" (slot '{slot}')" if is_plural else ""
            refs = tuple(x for x in (exposed.src, parent.src, inst_src) if x)
            if offered and len(candidates) > 1:
                diags.append(
                    error(
                        "phys-ambiguous-bus",
                        f"carrier '{carrier_name}' passes {kind.upper()} through socket "
                        f"'{exposed.name}' from parent socket '{parent.label}'{slot_note}, "
                        f"which has more than one {kind_query.upper()} bus "
                        f"({', '.join(candidates)}), and the wires do not show which "
                        "one is meant: it needs a gpio-map row for each pin of the bus, "
                        "and plug,bus-positions in both connector types",
                        refs,
                    )
                )
            elif offered:
                parent_bus = parent.buses[offered[0]]
                # Everything else is a fact of the physical controller, not of
                # the carrier, so it is the same behind the carrier.
                buses[kind] = replace(parent_bus, cs_pool=exposed.cs_pool.get(kind))
            else:
                wanted = on_wires if decided else next(iter(candidates), kind_query)
                missing[kind] = MissingBus(parent, slot, wanted)
        else:  # new scope: ("scope", dev-label)
            # shield,channel selects which downstream bus this composition
            # creates; loader/shields.py refuses a scope without one.
            assert exposed.channel is not None
            root = f"{carrier_name}_{marker[1]}"
            scope_path = socket_label  # per (carrier, channel); shared by co-plugged modules
            buses[kind] = BusRef(label=f"{root}_ch{exposed.channel}", path=scope_path)
            scope_entries.append((scope_path, (root, exposed.channel)))
    return buses, missing, diags, scope_entries


def compose_socket(
    socket_label: str,
    carrier_name: str,
    exposed: ExposedSocket,
    parents: dict[str, BoardSocket],
    inst_src: SourceRef | None,
    types: dict[str, ConnectorType] | None = None,
) -> tuple[BoardSocket, list[Diagnostic], list[ScopeEntry]]:
    """Pass-through composition over one or more named parents: exposed
    positions resolve to the NAMED parent's SoC pins, exposed buses to
    the named parent's controllers -- each gpio-map row and each
    pass-through bus carries its OWN slot, so a mixed-parent exposed
    socket routes different rows/buses through different parents. Pure
    over its arguments -- no Instance/Rig/Shield needed, only the
    exposure and the ALREADY-resolved parents (every one of the
    carrier's slots; the caller -- `resolve_one` -- guarantees this
    before ever calling in) -- so this is directly unit-testable
    against synthetic ExposedSocket/BoardSocket values. `parents` has
    exactly one entry, keyed by that slot's own name, for a single-plug
    carrier.

    A pass-through selects the named parent's bus of the same KIND, never
    an exact-name match -- the child-side qualified name (validated at
    parse time against the exposed type's own vocabulary) is independent
    of whatever the parent happens to call its own bus. If the parent
    offers MORE than one bus of that kind, the wires of the exposed socket
    decide, where `types` say on which positions each bus runs. Otherwise
    it is a loud ambiguity (phys-ambiguous-bus) rather than a guess.

    Returns (socket, diagnostics, scopes): a NEW synthesized
    BoardSocket, the findings, and any scope entries the composition
    created. Its inputs are read-only; the caller owns all three."""
    diags: list[Diagnostic] = []
    scope_entries: list[ScopeEntry] = []
    is_plural = len(parents) > 1

    gpio_map: dict[int, tuple[str, int, int]] = {}
    nexus_rows: list[tuple[int, str, int]] = []
    for pos, (slot, parent_pos, _flags) in exposed.gpio_map.items():
        parent = parents[slot]
        nexus_rows.append((pos, parent.nexus_label or parent.label, parent_pos))
        if parent_pos in parent.gpio_map:
            gpio_map[pos] = parent.gpio_map[parent_pos]
        # else: parent fragment doesn't route it -> stays socket-local (net key)

    pwm_map, pwm_nexus_rows, pwm_cells, pwm_unrouted = _compose_channel_map(
        "pwm", exposed.pwm_map, exposed.pwm_cells, parents
    )
    adc_map, adc_nexus_rows, adc_cells, adc_unrouted = _compose_channel_map(
        "adc", exposed.adc_map, exposed.adc_cells, parents
    )

    buses, missing_buses, d, bus_scope_entries = _compose_buses(
        socket_label, carrier_name, exposed, parents, inst_src, is_plural, types or {}
    )
    diags += d
    scope_entries += bus_scope_entries

    # Single-parent composition anchors the composed path to that one
    # parent's own path plus the exposed node's name -- golden-frozen
    # for every existing single-plug shield. A multi-parent composition
    # has no single parent path to anchor to, so it uses the
    # socket_label instead -- the <carrier>.<exposed> reference string,
    # unique per carrier instance and deterministic.
    if len(parents) == 1:
        (only_parent,) = parents.values()
        path = f"{only_parent.path}/{exposed.name}"
    else:
        path = socket_label

    socket = BoardSocket(
        label=socket_label,
        path=path,
        type_name=exposed.type_name,
        gpio_map=gpio_map,
        buses=buses,
        pwm_map=pwm_map,
        pwm_cells=pwm_cells,
        adc_map=adc_map,
        adc_cells=adc_cells,
        src=exposed.src,
        nexus_label=f"{carrier_name}_{exposed.name}",
        nexus_rows=nexus_rows,
        pwm_nexus_rows=pwm_nexus_rows,
        adc_nexus_rows=adc_nexus_rows,
        parents=dict(parents),
        unrouted=pwm_unrouted | adc_unrouted,
        missing_buses=missing_buses,
    )
    return socket, diags, scope_entries


def _compose_channel_map(
    fn: str,
    exposed_map: dict[int, tuple[str, int, int]],
    declared_cells: int | None,
    parents: dict[str, BoardSocket],
) -> tuple[
    dict[int, tuple[str, int]],
    list[tuple[int, str, int]],
    int | None,
    dict[tuple[str, int], tuple[BoardSocket, int, int | None]],
]:
    """The pwm/adc twin of `compose_socket`'s own gpio_map loop above,
    one function for both, because PWM and ADC need identical treatment.

    A row is left out of the map and recorded as unrouted if its parent
    does not route it, or if the parent has another cell count than the
    carrier declares (`declared_cells`). A carrier fits many boards and may
    offer more than the one it is on. An unrouted analog position is not a
    net, so a shield that uses it is refused (phys-function,
    analyzer/gpio.py).

    `fn` is "pwm" or "adc"; `exposed_map`/`declared_cells` are that
    function's own ExposedSocket fields. Returns (composed map, nexus
    rows, this socket's OWN carried cell count, unrouted rows as in
    BoardSocket.unrouted) -- the cell count is None whenever nothing
    actually composed (mirrors nexus_rows being empty in the same case: a
    socket with no resolved rows for a function has no nexus to synthesize
    for it either)."""
    composed: dict[int, tuple[str, int]] = {}
    nexus_rows: list[tuple[int, str, int]] = []
    unrouted: dict[tuple[str, int], tuple[BoardSocket, int, int | None]] = {}
    for pos, (slot, parent_pos, _filler) in exposed_map.items():
        parent = parents[slot]
        parent_map, parent_cells = parent.channels(fn)
        if parent_pos not in parent_map or parent_cells != declared_cells:
            unrouted[(fn, pos)] = (parent, parent_pos, declared_cells)
            continue
        composed[pos] = parent_map[parent_pos]
        nexus_rows.append((pos, parent.nexus_label or parent.label, parent_pos))

    cells = declared_cells if composed else None
    return composed, nexus_rows, cells, unrouted


def _subject(inst: Instance, slot: str) -> str:
    """The diagnostic subject phrase for one (instance, slot): bare
    `instance '<name>'` for a single-slot shield, golden-frozen
    byte-for-byte since a single-slot shield has nothing to
    disambiguate; slot-qualified for a plural one. Pure: builds a
    string from its two arguments alone."""
    if len(inst.shield.plugs) > 1:
        return f"instance '{inst.name}': slot '{slot}'"
    return f"instance '{inst.name}'"


def plain_board_name(board: str) -> str:
    """A board name or target without revision and qualifiers, which is how
    a rig names its files per board."""
    return re.split("[@/]", board, maxsplit=1)[0]


def declared_socket_candidates(rig: Rig, board: Board, decl: RigSocket) -> list[str]:
    """The sockets of `board` that `decl` could be, in the board's order:
    the assigned one alone if there is an assignment, else the one with
    the same name, else all of the same type. Exactly one candidate means
    `decl` is resolved. An assignment is returned as written, even if the
    board has no such socket. Pure over its arguments."""
    assigned = _assignment(rig, board, decl)
    if assigned is not None:
        return [assigned.label]
    if board.resolve(decl.name) is not None:
        return [decl.name]
    return [s.label for s in board.sockets.values() if mating_ok(decl.type_name, s.type_name)]


def _assignment(rig: Rig, board: Board, decl: RigSocket) -> SocketAssignment | None:
    per_board = rig.board_sockets.get(plain_board_name(board.name), {})
    return rig.socket_options.get(decl.name) or per_board.get(decl.name)


def _resolve_declared_socket(
    state: _ResolveState, inst: Instance, subject: str, decl: RigSocket
) -> BoardSocket | None:
    """The socket of the board that `decl` stands for, or None with a
    diagnostic: never a guess, as in `_infer_socket`."""
    rig, board = state.rig, state.board
    board_name = plain_board_name(board.name)
    assigned = _assignment(rig, board, decl)
    candidates = declared_socket_candidates(rig, board, decl)
    refs = [src for src in (inst.src, decl.src) if src]
    sockets = f"sockets of {board.name}: " + ", ".join(
        f"{s.label} ({s.type_name})" for s in board.sockets.values()
    )
    needs = f"{subject}: needs the {decl.type_name} socket '{decl.name}' of the rig"
    if len(candidates) == 1:
        socket = board.resolve(candidates[0])
        if socket is None:
            problem = f"which is '{candidates[0]}', but board '{board.name}' has no such socket"
        elif not mating_ok(decl.type_name, socket.type_name):
            problem = f"but '{socket.label}' of board '{board.name}' is of type {socket.type_name}"
        else:
            return socket
        if assigned is not None and assigned.src is not None:
            refs.append(assigned.src)
        message = f"{needs}, {problem}\n{sockets}"
    elif not candidates:
        message = f"{needs}, but board '{board.name}' has no socket of this type\n{sockets}"
    else:
        message = (
            f"{needs}, but board '{board.name}' has more than one\n"
            f"candidates: {', '.join(candidates)}\n"
            f"assign one in {RIG_BOARDS_DIR}/{board_name}.yml of the rig, or with "
            f"-DRIG={rig.name}:{decl.name}=<socket>"
        )
    state.diags.append(error("phys-socket", message, tuple(refs)))
    return None


@dataclass
class _ResolveState:
    """The mutable working state one `resolve_sockets` call threads
    through its recursion: the rig, the board and instance-by-name lookup
    every call needs, the diagnostics collected so far, and the socket/scope
    maps being built (memoized as resolution proceeds, so a socket
    resolved once is never resolved twice). NOT this pass's own
    returned value -- `resolve_sockets` assembles a fresh
    `SocketResolution` from `sockets`/`scopes` once resolution is
    complete, so no caller ever sees this state directly."""

    rig: Rig
    board: Board
    by_name: dict[str, Instance]
    types: dict[str, ConnectorType]
    diags: list[Diagnostic] = field(default_factory=list)
    sockets: dict[str, dict[str, BoardSocket]] = field(default_factory=dict)
    scopes: dict[str, tuple[str, int]] = field(default_factory=dict)


def _infer_socket(
    state: _ResolveState, inst: Instance, slot: str, plug_type: str
) -> BoardSocket | None:
    """Socket inference, per slot: `mating_ok` run in REVERSE across
    every board socket for THIS slot's own connector type, keeping the
    candidates instead of a boolean -- board sockets only, never a
    carrier's own exported ones (those come from instances, so the
    candidate set would change as instances are parsed, making
    inference order-dependent). Exactly one candidate resolves
    silently; zero or two-or-more is always an error, never a guess --
    an implementation that picks between several reasonable candidates
    is wrong however sensible its tie-break looks. No bipartite
    matching between slots either: two same-type slots on a
    two-candidate board both refuse independently -- the explicit
    `sockets:` map is the answer, not a tie-break of this function's
    own."""
    board = state.board
    subject = _subject(inst, slot)
    candidates = [s for s in board.sockets.values() if mating_ok(plug_type, s.type_name)]
    if not candidates:
        state.diags.append(
            error(
                "phys-socket",
                f"{subject}: shield '{inst.shield.name}' plugs "
                f"'{plug_type}', but no socket of board "
                f"'{board.name}' offers a matching type -- add an explicit "
                "socket: to a socket of a different type, or use a "
                "different board\n"
                f"sockets of {board.name}: "
                + ", ".join(f"{s.label} ({s.type_name})" for s in board.sockets.values()),
                (inst.src,) if inst.src else (),
            )
        )
        return None
    if len(candidates) > 1:
        state.diags.append(
            error(
                "phys-socket",
                f"{subject}: shield '{inst.shield.name}' plugs "
                f"'{plug_type}', which mates more than one socket "
                f"of board '{board.name}' -- add an explicit socket: to "
                "pick one\n"
                "candidates: " + ", ".join(s.label for s in candidates),
                (inst.src,) if inst.src else (),
            )
        )
        return None
    return candidates[0]


def _resolve_carrier_socket(
    state: _ResolveState,
    inst: Instance,
    subject: str,
    ref: str,
    stack: tuple[str, ...],
) -> BoardSocket | None:
    """The carrier-exported-socket branch of `_resolve_one`
    ("<carrier instance>.<exposed socket>"): a carrier's exposed socket
    may draw from ANY of its own plugs -- resolve EVERY slot the
    carrier declares before composing, regardless of which ones the
    NAMED exposed socket actually uses; any slot failing to resolve
    fails the whole composition (skip-don't-abort)."""
    carrier_name, _, exp_name = ref.partition(".")
    if inst.name in stack or carrier_name in stack:
        state.diags.append(
            error(
                "phys-socket",
                f"{subject}: socket nesting is cyclic ({ref})",
                (inst.src,) if inst.src else (),
            )
        )
        return None
    carrier = state.by_name.get(carrier_name)
    if carrier is None:
        state.diags.append(
            error(
                "phys-socket",
                f"{subject}: socket '{ref}' names no instance "
                f"'{carrier_name}' in this rig\n"
                f"instances: {', '.join(sorted(state.by_name))}",
                (inst.src,) if inst.src else (),
            )
        )
        return None
    parents: dict[str, BoardSocket] = {}
    for carrier_slot in carrier.shield.plugs:
        parent = _resolve_one(state, carrier, carrier_slot, stack + (inst.name,))
        if parent is None:
            return None
        parents[carrier_slot] = parent
    # resolved by the exposed node's DTS LABEL -- the same naming
    # authority config:/params:/wires: already share; a node name that
    # differs from its own label does not resolve.
    exposed = carrier.shield.exposed_socket(exp_name)
    if exposed is None:
        state.diags.append(
            error(
                "phys-socket",
                f"{subject}: carrier '{carrier_name}' (shield "
                f"'{carrier.shield.name}') exposes no socket '{exp_name}'\n"
                "exposed sockets: "
                + (', '.join(sorted(e.label for e in carrier.shield.exposes.values())) or 'none'),
                tuple(x for x in (inst.src, carrier.src) if x),
            )
        )
        return None
    socket, d, scope_entries = compose_socket(
        ref, carrier.name, exposed, parents, inst.src, state.types
    )
    state.diags.extend(d)
    for path, entry in scope_entries:
        state.scopes[path] = entry
    return socket


def _resolve_one(
    state: _ResolveState, inst: Instance, slot: str, stack: tuple[str, ...]
) -> BoardSocket | None:
    board = state.board
    cached = state.sockets.get(inst.name, {}).get(slot)
    if cached is not None:
        return cached
    subject = _subject(inst, slot)
    ref = inst.sockets.get(slot)
    plug_type = inst.shield.plugs[slot]
    if ref is None:  # inferred board socket
        socket = _infer_socket(state, inst, slot, plug_type)
    elif ref in state.rig.sockets:
        socket = _resolve_declared_socket(state, inst, subject, state.rig.sockets[ref])
    elif "." not in ref:  # board socket
        socket = board.resolve(ref)
        if socket is None:
            names = ", ".join(state.rig.sockets)
            declared = f"\nsockets of the rig: {names}" if names else ""
            state.diags.append(
                error(
                    "phys-socket",
                    f"{subject}: board '{board.name}' has no socket "
                    f"'{ref}'\n"
                    f"sockets of {board.name}: "
                    + ", ".join(f"{s.label} ({s.type_name})" for s in board.sockets.values())
                    + declared,
                    (inst.src,) if inst.src else (),
                )
            )
    else:  # carrier-exported socket
        socket = _resolve_carrier_socket(state, inst, subject, ref, stack)
    if socket is not None:
        state.sockets.setdefault(inst.name, {})[slot] = socket
    return socket


def _mating_diagnostic(
    inst: Instance, slot: str, plug_type: str, socket: BoardSocket
) -> Diagnostic | None:
    """Per slot: the socket this slot resolved to must actually
    mate the shield's own plug type. Returns the phys-mating finding, or
    None when it mates."""
    if mating_ok(plug_type, socket.type_name):
        return None
    return error(
        "phys-mating",
        f"{_subject(inst, slot)}: shield '{inst.shield.name}' plugs "
        f"'{plug_type}' but socket '{socket.label}' is a "
        f"'{socket.type_name}' socket — the connectors do not mate",
        tuple(x for x in (inst.src, socket.src) if x),
    )


def _where_bus_is_missing(socket: BoardSocket, bus: str) -> tuple[str, SourceRef | None]:
    """The socket that would have to offer `bus`, as the end of a message,
    and where to look. A bus that a carrier passes on is followed through
    all carriers."""
    end = socket
    slot_note = ""
    name: str | None = bus
    while name in end.missing_buses:
        assert name is not None
        is_plural = len(end.parents) > 1
        end, slot, name = end.missing_buses[name]
        slot_note = f" (slot '{slot}')" if is_plural else ""
    if end is socket:
        return f"'{socket.label}' does not expose socket,{bus}", socket.src
    reason = (
        f"does not expose socket,{name}"
        if name is not None
        else f"has no {(bus_kind_of(bus) or bus).upper()} on these pins"
    )
    return f"'{socket.label}' passes it on from '{end.label}'{slot_note}, which {reason}", end.src


def _subset_exposure_diagnostics(
    inst: Instance, slot: str, socket: BoardSocket
) -> list[Diagnostic]:
    """Per slot: which of the buses this slot's devices actually
    use are not among the ones its resolved socket exposes -- a bus
    needed only by ANOTHER slot must never be demanded of this one's
    socket."""
    used = {d.bus for d in inst.shield.devices if d.bus and d.plug == slot}
    diags: list[Diagnostic] = []
    for bus in subset_gaps(used, socket.buses):
        where, where_src = _where_bus_is_missing(socket, bus)
        diags.append(
            error(
                "phys-subset",
                f"{_subject(inst, slot)}: shield '{inst.shield.name}' needs the "
                f"socket's {bus.upper()} but {where} (subset exposure is declared by absence)",
                tuple(x for x in (inst.src, where_src) if x),
            )
        )
    return diags


def _distinct_slot_diagnostics(
    inst: Instance,
    resolved_slots: dict[str, BoardSocket],
) -> list[Diagnostic]:
    """Distinct slots of ONE instance must resolve to DISTINCT physical
    sockets -- one physical connector cannot take two plugs at
    once, checked regardless of the per-slot mating outcome (the
    impossibility is physical, not a function of whether the connector
    TYPES happen to agree). The stackability census below would only
    ever catch this as a non-stackable-type collision, and with a
    message that counts "instances" rather than slots -- a genuinely
    miscounting message for this case, which is exactly why this gets
    its own, precise diagnostic."""
    diags: list[Diagnostic] = []
    if len(resolved_slots) <= 1:
        return diags
    by_label: dict[str, list[str]] = {}
    for slot, socket in resolved_slots.items():
        by_label.setdefault(socket.label, []).append(slot)
    for label, slots in sorted(by_label.items()):
        if len(slots) > 1:
            diags.append(
                error(
                    "phys-socket",
                    f"instance '{inst.name}': slots "
                    f"{', '.join(repr(s) for s in sorted(slots))} both "
                    f"resolve to physical socket '{label}' — one "
                    "physical connector cannot take two plugs at once",
                    (inst.src,) if inst.src else (),
                )
            )
    return diags


def _stackability_diagnostics(
    per_socket: dict[str, list[tuple[Instance, BoardSocket]]], types: dict[str, ConnectorType]
) -> list[Diagnostic]:
    """The stackability sweep (final pass, over sorted RESOLVED socket
    labels): more than one instance mating a socket of a non-stackable
    connector type is refused."""
    diags: list[Diagnostic] = []
    for label, entries in sorted(per_socket.items()):
        if len(entries) < 2:
            continue
        ctype = types[entries[0][1].type_name]
        if not ctype.stackable:
            diags.append(
                error(
                    "phys-mating",
                    f"{len(entries)} instances mate socket '{label}' but connector type "
                    f"'{ctype.name}' takes exactly one module (not stackable): "
                    + ", ".join(inst.name for inst, _socket in entries),
                    tuple(inst.src for inst, _socket in entries if inst.src),
                )
            )
    return diags


def resolve_sockets(
    rig: Rig,
    board: Board,
    types: dict[str, ConnectorType],
) -> tuple[SocketResolution, list[Diagnostic]]:
    """The pass, PER SLOT: inference, mating, and subset exposure each
    run once per (instance, slot), independently (no bipartite matching
    between two slots of one instance). Returns the resolution (sockets
    + scopes) alongside every diagnostic, in a fixed discovery order
    that is golden-frozen: per-instance, per-slot-in-authoring-order
    mating/subset checks in rig.instances order, recursing into
    not-yet-resolved carriers depth-first; the stackability sweep last,
    over sorted RESOLVED socket labels. A single-plug shield has
    exactly one slot -- its name is read from `shield.plugs`, never
    assumed to be "plug" -- so it iterates exactly once and this order
    is trivially stable for it."""
    state = _ResolveState(
        rig=rig, board=board, by_name={i.name: i for i in rig.instances}, types=types
    )
    diags = state.diags
    sockets = state.sockets
    # keyed by the RESOLVED socket's own label, never the reference string
    # that named it -- a board socket can be named by either its defining
    # label or a conventional alias, so two instances (or two slots of
    # ONE instance) naming the SAME physical socket by DIFFERENT strings
    # must still land in the same bucket for the exclusivity check below
    # to see them.
    per_socket: dict[str, list[tuple[Instance, BoardSocket]]] = {}

    for inst in rig.instances:
        resolved_slots: dict[str, BoardSocket] = {}
        for slot, plug_type in inst.shield.plugs.items():
            socket = _resolve_one(state, inst, slot, ())
            if socket is None:
                continue
            log.debug(
                "instance '%s': slot '%s': resolved socket '%s' (%s)",
                inst.name,
                slot,
                socket.label,
                socket.type_name,
            )
            resolved_slots[slot] = socket
            mating_diag = _mating_diagnostic(inst, slot, plug_type, socket)
            if mating_diag is not None:
                diags.append(mating_diag)
                continue
            per_socket.setdefault(socket.label, []).append((inst, socket))
            diags.extend(_subset_exposure_diagnostics(inst, slot, socket))

        diags.extend(_distinct_slot_diagnostics(inst, resolved_slots))

    diags.extend(_stackability_diagnostics(per_socket, types))

    return SocketResolution(sockets=sockets, scopes=state.scopes), diags
