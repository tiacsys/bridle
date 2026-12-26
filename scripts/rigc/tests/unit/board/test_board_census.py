# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""board/census.py: the text-only census over board SOURCES that
`west rigs --boards-for` runs against, and `boards_for`'s own conformance
query over synthetic Rig/Board values.

No corpus rig omits `socket:` today (checked: all 41 instance socket
references are explicit), so the inference-path tests below are the ONLY
place that discrimination is exercised at all -- these tests carry the
slice, pure and millisecond-fast."""

from __future__ import annotations

import textwrap
from dataclasses import replace
from pathlib import Path

from rigc.board.census import (
    BoardVerdict,
    CensusBoard,
    ChannelMap,
    SocketChoice,
    board_targets,
    boards_for,
    census_board,
    census_boards,
    scan_socket_nodes,
    socket_choices,
    with_channels,
)
from rigc.diag import SourceRef
from rigc.model import (
    Board,
    BoardSocket,
    BusRef,
    ConnectorType,
    Device,
    FunctionRef,
    Instance,
    Rig,
    RigSocket,
    Shield,
    SocketAssignment,
)
from rigc.tests.unit.analyzer.test_sockets import _ctype, _inst, _parent, _shield

# ---------------------------------------------------------------- census_board fixtures

_BOARD_YML_ONE_VARIANT = textwrap.dedent("""\
    board:
      extend: nucleo_f401re
      variants:
        - name: rig
          qualifier: stm32f401xe
    """)

_BOARD_YML_TWO_VARIANTS = textwrap.dedent("""\
    board:
      extend: mikroe_quail
      variants:
        - name: rig
          qualifier: stm32f427xx
        - name: rig2
          qualifier: stm32f427yy
    """)

_BOARD_YML_NEITHER_SHAPE = textwrap.dedent("""\
    board:
      revision:
        default: "1.0.0"
        revisions:
          - name: "1.0.0"
    """)

_TWO_LABEL_FRAGMENT = textwrap.dedent("""\
    / {
        board_ard: arduino_r3: connector_arduino_r3 {
            compatible = "socket,arduino-r3";
            socket,i2c = <&i2c1>;
            socket,spi = <&spi1>;
        };
    };
    """)

_NO_BUS_FRAGMENT = textwrap.dedent("""\
    / {
        bare_socket: connector_bare {
            compatible = "socket,bare";
        };
    };
    """)

_FRAGMENT_A = textwrap.dedent("""\
    / {
        sock_a: connector_a {
            compatible = "socket,typea";
        };
    };
    """)

_FRAGMENT_B = textwrap.dedent("""\
    / {
        sock_b: connector_b {
            compatible = "socket,typeb";
        };
    };
    """)


def test_census_board_keys_sockets_by_the_defining_label_only() -> None:
    boards = census_board(_BOARD_YML_ONE_VARIANT, [("f.dtsi", _TWO_LABEL_FRAGMENT)])
    assert len(boards) == 1
    board = boards[0].board
    assert set(board.sockets) == {"board_ard"}
    assert board.aliases == {"arduino_r3": "board_ard"}


def test_census_board_type_name_stays_dashed() -> None:
    """compatible = "socket,arduino-r3" must project as "arduino-r3",
    never underscored -- the census's value
    feeds mating_ok against shield.plugs, which uses the identical dashed
    spelling."""
    boards = census_board(_BOARD_YML_ONE_VARIANT, [("f.dtsi", _TWO_LABEL_FRAGMENT)])
    socket = boards[0].board.sockets["board_ard"]
    assert socket.type_name == "arduino-r3"


def test_census_board_records_declared_bus_kinds() -> None:
    boards = census_board(_BOARD_YML_ONE_VARIANT, [("f.dtsi", _TWO_LABEL_FRAGMENT)])
    socket = boards[0].board.sockets["board_ard"]
    assert set(socket.buses) == {"i2c", "spi"}
    assert "uart" not in socket.buses


def test_census_board_socket_declaring_no_bus_props_has_empty_buses() -> None:
    boards = census_board(_BOARD_YML_ONE_VARIANT, [("f.dtsi", _NO_BUS_FRAGMENT)])
    socket = boards[0].board.sockets["bare_socket"]
    assert socket.buses == {}


def test_census_board_records_qualified_named_bus_kinds() -> None:
    """A connector type naming more than one bus of a kind suffixes it
    with a role -- the census's own bus-membership scan must recognize
    the QUALIFIED name as a distinct member, in lockstep with
    board/project.py's own regex, or --boards-for silently stops recognizing
    a shield that needs a named bus."""
    fragment = textwrap.dedent("""\
        / {
            multibus_sock: connector_multibus {
                compatible = "socket,fixture-multibus";
                socket,spi-sensors = <&spi_a>;
                socket,spi-motors = <&spi_b>;
            };
        };
        """)
    boards = census_board(_BOARD_YML_ONE_VARIANT, [("f.dtsi", fragment)])
    socket = boards[0].board.sockets["multibus_sock"]
    assert set(socket.buses) == {"spi-sensors", "spi-motors"}


def test_census_board_does_not_mistake_a_cs_pool_property_for_a_bus() -> None:
    """Negative control: a named bus's own "-cs-pool" property must never
    be counted as a SECOND bus of that name."""
    fragment = textwrap.dedent("""\
        / {
            multibus_sock: connector_multibus {
                compatible = "socket,fixture-multibus";
                socket,spi-sensors = <&spi_a>;
                socket,spi-sensors-cs-pool = <10>;
            };
        };
        """)
    boards = census_board(_BOARD_YML_ONE_VARIANT, [("f.dtsi", fragment)])
    socket = boards[0].board.sockets["multibus_sock"]
    assert set(socket.buses) == {"spi-sensors"}


def test_census_board_two_variants_yield_two_targets_over_one_socket_set() -> None:
    boards = census_board(_BOARD_YML_TWO_VARIANTS, [("f.dtsi", _TWO_LABEL_FRAGMENT)])
    assert {cb.target for cb in boards} == {
        "mikroe_quail/stm32f427xx/rig",
        "mikroe_quail/stm32f427yy/rig2",
    }
    assert len(boards) == 2
    assert set(boards[0].board.sockets) == set(boards[1].board.sockets) == {"board_ard"}


def test_census_board_skips_a_board_yml_with_neither_shape() -> None:
    assert census_board(_BOARD_YML_NEITHER_SHAPE, []) == []


def test_board_targets_skips_a_variant_entry_missing_its_qualifier() -> None:
    """The skip is per ENTRY, not per file: a board.yml whose variants
    mix a complete entry with an incomplete one yields the complete one
    alone. Pinned separately from the whole-file skip above: an
    entry-level skip that silently emptied the list would make a real
    board invisible to the census rather than merely partial."""
    mixed = textwrap.dedent("""\
        board:
          extend: some_board
          variants:
            - name: rig
              qualifier: soc1
            - name: no_qualifier_here
            - not_even_a_mapping
        """)
    assert board_targets(mixed) == [("some_board", "some_board/soc1/rig")]


def _native(name: str, *socs: str) -> str:
    return f"board:\n  name: {name}\n  socs:\n" + "".join(f"    - name: {s}\n" for s in socs)


def test_board_targets_of_a_native_board() -> None:
    cases: list[tuple[str, list[str], list[str]]] = [
        # Without twister files, board.yml's own SoCs are all there is.
        (_native("lotus", "samd21"), [], ["lotus/samd21"]),
        (_native("duo", "soc1", "soc2"), [], ["duo/soc1", "duo/soc2"]),
        # An identifier may leave out the only SoC; the target never does.
        (_native("lotus", "samd21"), ["lotus"], ["lotus/samd21"]),
        # The CPU clusters are named nowhere but in the identifiers.
        (
            _native("motion", "rp2350a"),
            ["motion/rp2350a/hazard3_0", "motion/rp2350a/m33_0"],
            ["motion/rp2350a/hazard3_0", "motion/rp2350a/m33_0"],
        ),
        # Revisions differ in no socket, so they collapse into one target.
        (_native("mini", "rp2040"), ["mini@4mb/rp2040", "mini@16mb/rp2040"], ["mini/rp2040"]),
        # Another board's identifier in the same directory is not this board's.
        (_native("mini", "rp2040"), ["mini_plus/rp2350a"], ["mini/rp2040"]),
    ]
    for board_yml, identifiers, expected in cases:
        twister = [f"# twister\nidentifier: {i}\nname: Some Board\n" for i in identifiers]
        targets = [target for _name, target in board_targets(board_yml, twister)]
        assert targets == expected, (board_yml, identifiers)


def test_board_targets_of_a_board_yml_declaring_several_boards() -> None:
    boards = textwrap.dedent("""\
        boards:
          - name: one
            socs: [{name: soc1}]
          - name: two
            socs: [{name: soc2}]
        """)
    assert board_targets(boards) == [("one", "one/soc1"), ("two", "two/soc2")]


def test_census_boards_reads_native_boards_and_extensions_from_a_board_root(
    tmp_path: Path,
) -> None:
    """The edge: what is read from disk, and that a board without sockets
    is left out rather than listed with none."""
    for name, board_yml, files in (
        ("native", _native("native", "soc1"), {"sockets.dtsi": _FRAGMENT_A}),
        ("extended", _BOARD_YML_ONE_VARIANT, {"ext.dts": _FRAGMENT_B}),
        ("plain", _native("plain", "soc1"), {"plain.dts": "/ { };\n"}),
    ):
        directory = tmp_path / "boards" / "vendor" / name
        directory.mkdir(parents=True)
        (directory / "board.yml").write_text(board_yml)
        for filename, text in files.items():
            (directory / filename).write_text(text)
    (tmp_path / "boards/vendor/native/native.yaml").write_text("identifier: native/soc1/cpu0\n")

    found = [(cb.target, cb.dir, set(cb.board.sockets)) for cb in census_boards([str(tmp_path)])]
    assert found == [
        ("native/soc1/cpu0", tmp_path / "boards/vendor/native", {"sock_a"}),
        ("nucleo_f401re/stm32f401xe/rig", tmp_path / "boards/vendor/extended", {"sock_b"}),
    ]


def test_scan_socket_nodes_yields_only_socket_compatible_nodes() -> None:
    """Two distinct non-socket shapes a real board fragment mixes in with
    its sockets, both of which must be passed over rather than
    manufacturing a socket with an empty type:

      * a labelled node with some OTHER compatible (`leds`) -- this one
        DOES match the node pattern, and is rejected on its compatible;
      * a phandle-target reference to a node the fragment's own file never
        defines (lotus's `adc0: &adc {};`) -- the shape that makes a regex
        scan viable at all, since it is not standalone-parseable. Its `&`
        is not a word character, so the node pattern never matches it in
        the first place.

    Both are asserted because they fail for different reasons, and a test
    naming only the second would leave the compatible check itself
    unexercised."""
    text = textwrap.dedent("""\
        / {
            adc0: &adc {};
            board_leds: leds {
                compatible = "gpio-leds";
            };
            real_sock: connector_real {
                compatible = "socket,grove";
            };
        };
        """)
    assert [n.labels[0] for n in scan_socket_nodes("f.dtsi", text)] == ["real_sock"]


def test_scan_socket_nodes_reads_past_comments_strings_and_child_nodes() -> None:
    """Each of these used to drop the socket without a word, so the board
    vanished from `--boards-for`. A commented-out property or socket must
    not count either, and a child's properties are not the socket's."""
    text = textwrap.dedent("""\
        / {
            /* old_sock: gone { compatible = "socket,grove"; }; */
            a_sock: connector-a@0 {
                /* routed as { D0, D1 } */
                compatible = "socket,arduino-r3"; // not a }
                description = "a { in /* text";
                socket,i2c = <&i2c1>;
                /* socket,uart = <&uart1>; */
                child {
                    socket,spi = <&spi1>;
                };
            };
            outer: holder {
                compatible = "simple-bus";
                b_sock: connector_b {
                    compatible = "socket,grove";
                };
            };
        };
        """)
    found = [
        (n.labels, n.name, n.type_name, n.buses, n.line) for n in scan_socket_nodes("f.dtsi", text)
    ]
    assert found == [
        (["a_sock"], "connector-a@0", "arduino-r3", ["i2c"], 3),
        (["b_sock"], "connector_b", "grove", [], 15),
    ]


def test_census_board_collects_sockets_across_several_fragments() -> None:
    boards = census_board(
        _BOARD_YML_ONE_VARIANT, [("a.dtsi", _FRAGMENT_A), ("b.dtsi", _FRAGMENT_B)]
    )
    assert set(boards[0].board.sockets) == {"sock_a", "sock_b"}


# ---------------------------------------------------------------- boards_for


def _census(target: str, board: Board) -> CensusBoard:
    return CensusBoard(target=target, dir=None, board=board)


def _device_needing(bus: str) -> Device:
    return Device(
        name="d",
        label="d",
        compatible=None,
        bus=bus,
        group=None,
        reg=None,
        addr_from=None,
        cs_position=None,
    )


def test_boards_for_conforms_via_the_defining_label() -> None:
    board = Board(name="b", sockets={"ard": _parent(label="ard", path="/ard")})
    inst = _inst("i1", "ard", _shield())
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(rig, {"arduino-r3": _ctype()}, [_census("t1", board)])

    assert verdicts == [BoardVerdict(target="t1", conforms=True, diags=[])]


def test_boards_for_conforms_via_the_conventional_alias() -> None:
    """The same rig naming the CONVENTIONAL alias (rather than the
    board-prefixed defining label) conforms against the identical
    board -- resolve_sockets goes through Board.resolve, not a bare
    dict lookup."""
    socket = _parent(label="nucleo_ard", path="/nucleo_ard")
    board = Board(name="b", sockets={"nucleo_ard": socket}, aliases={"arduino_r3": "nucleo_ard"})
    inst = _inst("i1", "arduino_r3", _shield())
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(rig, {"arduino-r3": _ctype()}, [_census("t1", board)])

    assert verdicts[0].conforms is True


def test_boards_for_type_mismatch_does_not_conform() -> None:
    socket = BoardSocket(label="mb", path="/mb", type_name="mikrobus", gpio_map={}, buses={})
    board = Board(name="b", sockets={"mb": socket})
    inst = _inst("i1", "mb", _shield(plugs="arduino-r3"))
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(rig, {"arduino-r3": _ctype()}, [_census("t1", board)])

    assert verdicts[0].conforms is False


def test_boards_for_bus_subset_gap_does_not_conform() -> None:
    """The real shield-uart-subset-frdm shape: a shield needing UART
    against a socket declaring no socket,uart does not conform."""
    socket = BoardSocket(label="ard", path="/ard", type_name="arduino-r3", gpio_map={}, buses={})
    board = Board(name="b", sockets={"ard": socket})
    shield = Shield(
        name="sh", label="sh", plugs={"plug": "arduino-r3"}, devices=[_device_needing("uart")]
    )
    inst = _inst("i1", "ard", shield)
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(rig, {"arduino-r3": _ctype()}, [_census("t1", board)])

    assert verdicts[0].conforms is False


def test_boards_for_inference_one_candidate_conforms() -> None:
    board = Board(name="b", sockets={"ard": _parent(label="ard", path="/ard")})
    inst = _inst("i1", None, _shield())  # socket: omitted
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(rig, {"arduino-r3": _ctype()}, [_census("t1", board)])

    assert verdicts[0].conforms is True


def test_boards_for_inference_two_candidates_does_not_conform() -> None:
    board = Board(
        name="b",
        sockets={
            "ard1": _parent(label="ard1", path="/ard1"),
            "ard2": _parent(label="ard2", path="/ard2"),
        },
    )
    inst = _inst("i1", None, _shield())
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(rig, {"arduino-r3": _ctype()}, [_census("t1", board)])

    assert verdicts[0].conforms is False


def test_boards_for_inference_zero_candidates_does_not_conform() -> None:
    socket = BoardSocket(label="mb", path="/mb", type_name="mikrobus", gpio_map={}, buses={})
    board = Board(name="b", sockets={"mb": socket})
    inst = _inst("i1", None, _shield(plugs="arduino-r3"))  # no match at all
    rig = Rig(name="r", instances=[inst])

    verdicts = boards_for(
        rig, {"arduino-r3": _ctype(), "mikrobus": _ctype(name="mikrobus")}, [_census("t1", board)]
    )

    assert verdicts[0].conforms is False


def test_boards_for_two_instances_on_a_non_stackable_socket_does_not_conform() -> None:
    board = Board(name="b", sockets={"ard": _parent(label="ard", path="/ard")})
    shield = _shield()
    inst1 = _inst("i1", "ard", shield)
    inst2 = _inst("i2", "ard", shield)
    rig = Rig(name="r", instances=[inst1, inst2])

    verdicts = boards_for(rig, {"arduino-r3": _ctype(stackable=False)}, [_census("t1", board)])

    assert verdicts[0].conforms is False


# ---------------------------------------------------------------- socket_choices


def _three_sockets() -> CensusBoard:
    """Two sockets with I2C, one without."""
    i2c = {"i2c": BusRef(label="", path="")}
    sockets = {
        label: BoardSocket(
            label=label, path=f"/{label}", type_name="arduino-r3", gpio_map={}, buses=buses
        )
        for label, buses in (("a", i2c), ("b", i2c), ("c", {}))
    }
    return _census("t1", Board(name="b", sockets=sockets))


def _choices(*instances: Instance) -> list[SocketChoice]:
    types = {"arduino-r3": _ctype(stackable=False)}
    return socket_choices(Rig(name="r", instances=list(instances)), types, _three_sockets())


def test_socket_choices_names_every_mating_socket() -> None:
    assert _choices(_inst("i1", None, _shield())) == [SocketChoice("i1", "socket", ["a", "b", "c"])]


def test_socket_choices_leaves_out_a_socket_without_the_bus_the_shield_needs() -> None:
    shield = Shield(
        name="sh", label="sh", plugs={"plug": "arduino-r3"}, devices=[_device_needing("i2c")]
    )
    assert _choices(_inst("i1", None, shield)) == [SocketChoice("i1", "socket", ["a", "b"])]


def test_socket_choices_leaves_out_a_socket_another_module_occupies() -> None:
    found = _choices(_inst("i1", "a", _shield()), _inst("i2", None, _shield()))
    assert found == [SocketChoice("i2", "socket", ["b", "c"])]


def test_socket_choices_names_the_slot_of_a_shield_with_several_plugs() -> None:
    shield = Shield(name="sh", label="sh", plugs={"left": "arduino-r3", "right": "arduino-r3"})
    inst = Instance(name="i1", shield=shield, sockets={"left": "a", "right": None})
    assert _choices(inst) == [SocketChoice("i1", "socket.right", ["b", "c"])]


def _declaring_rig(**files: str) -> Rig:
    """A rig that declares the socket `mine`, with its file per board."""
    return Rig(
        name="r",
        instances=[_inst("i1", "mine", _shield())],
        sockets={"mine": RigSocket("mine", "arduino-r3")},
        board_sockets={board: {"mine": SocketAssignment(s)} for board, s in files.items()},
    )


def test_socket_choices_names_a_socket_the_rig_declares() -> None:
    types = {"arduino-r3": _ctype(stackable=False)}
    found = socket_choices(_declaring_rig(), types, _three_sockets())
    assert found == [SocketChoice("", "mine", ["a", "b", "c"])]


def test_boards_for_uses_the_file_of_each_board() -> None:
    types = {"arduino-r3": _ctype(stackable=False)}
    rig = _declaring_rig(b="a", other="x")
    assert [v.conforms for v in boards_for(rig, types, [_three_sockets()])] == [True]
    assert socket_choices(rig, types, _three_sockets()) == []


def test_socket_choices_is_empty_when_naming_a_socket_would_not_help() -> None:
    # Nothing is ambiguous.
    assert _choices(_inst("i1", "a", _shield())) == []
    # No socket has the bus.
    uart = Shield(
        name="sh", label="sh", plugs={"plug": "arduino-r3"}, devices=[_device_needing("uart")]
    )
    assert _choices(_inst("i1", None, uart)) == []
    # Another module does not fit this board at all.
    assert _choices(_inst("i1", None, _shield()), _inst("i2", "elsewhere", _shield())) == []


# ---------------------------------------------------------------- PWM and ADC

_CHANNEL_FRAGMENT = textwrap.dedent("""\
    / {
        both: connector_both {
            compatible = "socket,grove";
            #pwm-cells = <2>;
            pwm-map-mask = <0xffffffff 0x0>;
            pwm-map = <GROVE_SIG0 0 &tcc0 1 0>, /* <GROVE_VCC 0 &tcc9 9 0>, */
                      <GROVE_SIG1 0 &tcc1 0 0>;
            #io-channel-cells = <1>;
            io-channel-map = <GROVE_SIG0 &adc0 4>;
        };
        first: connector_first {
            compatible = "socket,grove";
            #pwm-cells = <3>;
            pwm-map = <0 0 0 &pwm1 3 0 0>;
        };
        plain: connector_plain {
            compatible = "socket,grove";
        };
    };
    """)


def _grove() -> ConnectorType:
    return replace(_ctype(name="grove", stackable=False), index2name={0: "SIG0", 1: "SIG1"})


def _using(function: str, position: int) -> Instance:
    """A module with one device that uses `position` as `function`."""
    ref = FunctionRef(
        prop=f"{function}s", position=position, flags=0, src=SourceRef("s", 1), function=function
    )
    device = replace(_device_needing("i2c"), bus=None, function_refs=[ref])
    shield = Shield(name="sh", label="sh", plugs={"plug": "grove"}, devices=[device])
    return Instance(name="i1", shield=shield, sockets={"plug": None})


def test_scan_socket_nodes_reads_the_channel_maps() -> None:
    found = {n.labels[0]: n.channels for n in scan_socket_nodes("f.dtsi", _CHANNEL_FRAGMENT)}
    assert found == {
        "both": {
            "pwm": ChannelMap(2, [("GROVE_SIG0", "tcc0"), ("GROVE_SIG1", "tcc1")]),
            "adc": ChannelMap(1, [("GROVE_SIG0", "adc0")]),
        },
        "first": {"pwm": ChannelMap(3, [("0", "pwm1")])},
        "plain": {},
    }


def test_channel_map_rows_may_share_one_pair_of_brackets() -> None:
    one = _CHANNEL_FRAGMENT.replace("1 0>, /*", "1 0 /*").replace("<GROVE_SIG1", "GROVE_SIG1")
    assert one != _CHANNEL_FRAGMENT
    both = next(scan_socket_nodes("f.dtsi", one))
    assert both.channels["pwm"].rows == [("GROVE_SIG0", "tcc0"), ("GROVE_SIG1", "tcc1")]


def test_only_sockets_that_route_the_position_are_offered_for_pwm_and_adc() -> None:
    board = census_board(_native("b", "soc"), [("f.dtsi", _CHANNEL_FRAGMENT)])[0]
    types = {"grove": _grove()}

    def offered(function: str, position: int) -> list[str]:
        rig = Rig(name="r", instances=[_using(function, position)])
        return [label for c in socket_choices(rig, types, board) for label in c.sockets]

    assert offered("gpio", 0) == ["both", "first", "plain"]
    assert offered("pwm", 0) == ["both", "first"]
    assert offered("pwm", 1) == ["both"]
    assert offered("adc", 0) == ["both"]
    assert offered("adc", 1) == []


def test_boards_for_refuses_a_named_socket_without_the_function() -> None:
    boards = census_board(_native("b", "soc"), [("f.dtsi", _CHANNEL_FRAGMENT)])
    for label, conforms in (("first", True), ("plain", False)):
        rig = Rig(name="r", instances=[replace(_using("pwm", 0), sockets={"plug": label})])
        verdict = boards_for(rig, {"grove": _grove()}, boards)[0]
        assert verdict.conforms is conforms, label


def test_a_channel_map_row_that_cannot_be_read_rules_nothing_out() -> None:
    text = _CHANNEL_FRAGMENT.replace("GROVE_SIG1 0 &tcc1", "OTHER_NAME 0 &tcc1")
    board = census_board(_native("b", "soc"), [("f.dtsi", text)])[0]
    assert set(with_channels(board, {"grove": _grove()}).sockets["both"].pwm_map) == {0, 1}
