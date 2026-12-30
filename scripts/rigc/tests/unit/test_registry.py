# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Unit: registry -- the connector-type registry, assembled from a
synthetic unified binding + a synthetic dt-bindings/connector/<type>.h
index header (fixtures are purpose-built, never a copy of a real
connector type). No cpp/subprocess anywhere in this path --
`load_types`/`parse_header_indices` are pure file I/O.
"""

from __future__ import annotations

from pathlib import Path

import pytest
import yaml

from rigc.diag import LoadError, SourceRef
from rigc.model import ConnectorType
from rigc.registry import load_types


def _write_type(
    root: Path, name: str, *, positions: dict, bus_proxies=(), stackable=True, cs_pool=()
) -> None:
    yaml_dir = root / "connectors"
    yaml_dir.mkdir(parents=True, exist_ok=True)
    header_dir = root / "include" / "dt-bindings" / "connector"
    header_dir.mkdir(parents=True, exist_ok=True)

    properties: dict = {}
    if stackable:
        properties["socket,stackable"] = {"type": "boolean"}
    if cs_pool:
        properties["socket,cs-pool"] = {"type": "array", "default": list(cs_pool)}

    prefix = f"{name.upper()}_"
    binding = {
        "compatible": f"socket,{name}",
        "properties": properties,
        "plug,bus-proxies": list(bus_proxies),
        "plug,position-prefix": prefix,
        "plug,positions": {pname: {"function": func} for pname, func in positions.items()},
    }
    (yaml_dir / f"{name}.yaml").write_text(yaml.safe_dump(binding))

    defines = [f"#define {prefix}{pname}\t{i}" for i, pname in enumerate(positions)]
    (header_dir / f"{name}.h").write_text(
        f"#ifndef DT_BINDINGS_CONNECTOR_{name.upper()}_H_\n"
        f"#define DT_BINDINGS_CONNECTOR_{name.upper()}_H_\n" + "\n".join(defines) + "\n#endif\n"
    )


def test_load_types_assembles_one_synthetic_type(tmp_path: Path) -> None:
    _write_type(
        tmp_path,
        "fixture_type",
        positions={"SIG0": "gpio", "SIG1": "gpio"},
        bus_proxies=["i2c"],
        stackable=True,
        cs_pool=[0],
    )
    types, _deps = load_types(
        connector_dirs=[str(tmp_path / "connectors")], header_dirs=[str(tmp_path / "include")]
    )
    assert set(types) == {"fixture_type"}
    ctype = types["fixture_type"]
    assert isinstance(ctype, ConnectorType)
    assert ctype.name == "fixture_type"
    assert ctype.bus_proxies == ["i2c"]
    assert ctype.stackable is True
    assert ctype.cs_pool == {"spi": [0]}
    assert set(ctype.positions) == {"SIG0", "SIG1"}
    assert ctype.positions["SIG0"].index == 0
    assert ctype.positions["SIG0"].function == "gpio"
    assert ctype.index2name[0] == "SIG0"
    assert ctype.index2name[1] == "SIG1"


def test_load_types_records_every_file_it_opened_as_deps(tmp_path: Path) -> None:
    _write_type(tmp_path, "fixture_type", positions={"SIG0": "gpio"})
    _types, deps = load_types(
        connector_dirs=[str(tmp_path / "connectors")], header_dirs=[str(tmp_path / "include")]
    )
    yaml_path = str((tmp_path / "connectors" / "fixture_type.yaml").resolve())
    header_path = str(
        (tmp_path / "include" / "dt-bindings" / "connector" / "fixture_type.h").resolve()
    )
    assert yaml_path in deps
    assert header_path in deps


def test_load_types_empty_directory_yields_no_types(tmp_path: Path) -> None:
    types, deps = load_types(connector_dirs=[str(tmp_path / "nonexistent")])
    assert types == {}
    assert deps == frozenset()


def test_load_types_posname_falls_back_for_an_unknown_index(tmp_path: Path) -> None:
    _write_type(tmp_path, "fixture_type", positions={"SIG0": "gpio"})
    types, _ = load_types(
        connector_dirs=[str(tmp_path / "connectors")], header_dirs=[str(tmp_path / "include")]
    )
    ctype = types["fixture_type"]
    assert ctype.posname(0) == "SIG0"
    assert ctype.posname(99) == "position 99"


def test_load_types_stackable_false_when_key_absent(tmp_path: Path) -> None:
    _write_type(tmp_path, "fixture_type", positions={}, stackable=False)
    types, _ = load_types(
        connector_dirs=[str(tmp_path / "connectors")], header_dirs=[str(tmp_path / "include")]
    )
    assert types["fixture_type"].stackable is False


def test_load_types_widens_cs_pool_per_named_bus(tmp_path: Path) -> None:
    """A multi-bus connector type's cs_pool is keyed by the QUALIFIED bus
    name -- a named bus's own "socket,<kind>-<role>-cs-pool" default,
    alongside (in a different type) the legacy role-less "socket,cs-pool"
    default, which always means the bare "spi" bus."""
    yaml_dir = tmp_path / "connectors"
    yaml_dir.mkdir(parents=True)
    header_dir = tmp_path / "include" / "dt-bindings" / "connector"
    header_dir.mkdir(parents=True)
    binding = {
        "compatible": "socket,fixture_multibus",
        "properties": {
            "socket,spi-sensors-cs-pool": {"type": "array", "default": [10]},
            "socket,spi-motors-cs-pool": {"type": "array", "default": [11]},
        },
        "plug,bus-proxies": ["spi-sensors", "spi-motors"],
        "plug,positions": {},
    }
    (yaml_dir / "fixture_multibus.yaml").write_text(yaml.safe_dump(binding))
    (header_dir / "fixture_multibus.h").write_text(
        "#ifndef DT_BINDINGS_CONNECTOR_FIXTURE_MULTIBUS_H_\n"
        "#define DT_BINDINGS_CONNECTOR_FIXTURE_MULTIBUS_H_\n"
        "#endif\n"
    )

    types, _ = load_types(connector_dirs=[str(yaml_dir)], header_dirs=[str(tmp_path / "include")])

    assert types["fixture_multibus"].cs_pool == {"spi-sensors": [10], "spi-motors": [11]}


def test_a_defective_connector_type_is_a_load_error(tmp_path: Path) -> None:
    """Three ways a binding and its header can disagree; each names the
    type and is anchored at the binding."""
    _write_type(tmp_path, "fixture_type", positions={"SIG0": "gpio", "SIG1": "gpio"})
    binding = tmp_path / "connectors" / "fixture_type.yaml"
    header = tmp_path / "include" / "dt-bindings" / "connector" / "fixture_type.h"
    good = binding.read_text()

    def _message() -> str:
        with pytest.raises(LoadError) as excinfo:
            load_types(
                connector_dirs=[str(binding.parent)], header_dirs=[str(tmp_path / "include")]
            )
        (d,) = excinfo.value.diags
        assert d.code == "lang-connector-binding"
        assert d.refs == (SourceRef(str(binding), 1),)
        assert "'fixture_type'" in d.message
        return d.message

    binding.write_text(good.replace("SIG1", "SIG9"))
    assert "'SIG9'" in _message()
    for broken in ("a: [", "- a\n", ""):
        binding.write_text(broken)
        _message()
    binding.write_text(good)
    header.unlink()
    assert "fixture_type.h" in _message()


def test_load_types_reads_where_each_bus_runs(tmp_path: Path) -> None:
    """Resolved to header indices; a position no header defines is refused
    like any other, and a type without the key has none."""
    _write_type(tmp_path, "fixture_type", positions={"A": "gpio", "B": "gpio"})
    roots = {
        "connector_dirs": [str(tmp_path / "connectors")],
        "header_dirs": [str(tmp_path / "include")],
    }
    assert load_types(**roots)[0]["fixture_type"].bus_positions == {}

    path = tmp_path / "connectors" / "fixture_type.yaml"
    binding = yaml.safe_load(path.read_text())
    binding["plug,bus-positions"] = {"i2c": ["B", "A"]}
    path.write_text(yaml.safe_dump(binding))
    assert load_types(**roots)[0]["fixture_type"].bus_positions == {"i2c": [1, 0]}

    binding["plug,bus-positions"] = {"i2c": ["NOPE"]}
    path.write_text(yaml.safe_dump(binding))
    with pytest.raises(LoadError) as e:
        load_types(**roots)
    assert "'NOPE'" in e.value.diags[0].message


def test_load_types_requires_a_prefix_when_the_header_defines_positions(tmp_path: Path) -> None:
    roots = {
        "connector_dirs": [str(tmp_path / "connectors")],
        "header_dirs": [str(tmp_path / "include")],
    }
    path = tmp_path / "connectors" / "fixture_type.yaml"

    _write_type(tmp_path, "fixture_type", positions={"SIG0": "gpio"})
    ctype = load_types(**roots)[0]["fixture_type"]
    assert ctype.position_index("FIXTURE_TYPE_SIG0") == 0
    assert ctype.posname_qualified(0) == "SIG0 (FIXTURE_TYPE_SIG0)"

    # Also without claimable positions: messages and the config sheet use
    # the names of all positions in the header.
    binding = yaml.safe_load(path.read_text())
    del binding["plug,position-prefix"], binding["plug,positions"]
    for extra in ({}, {"plug,position-prefix": None}, {"plug,position-prefix": 5}):
        path.write_text(yaml.safe_dump({**binding, **extra}))
        with pytest.raises(LoadError) as e:
            load_types(**roots)
        assert e.value.diags[0].code == "lang-connector-binding"
        assert "plug,position-prefix" in e.value.diags[0].message


def test_load_types_needs_no_prefix_for_a_header_without_positions(tmp_path: Path) -> None:
    _write_type(tmp_path, "fixture_type", positions={})
    path = tmp_path / "connectors" / "fixture_type.yaml"
    binding = yaml.safe_load(path.read_text())
    del binding["plug,position-prefix"]
    path.write_text(yaml.safe_dump(binding))
    types, _deps = load_types(
        connector_dirs=[str(tmp_path / "connectors")], header_dirs=[str(tmp_path / "include")]
    )
    assert types["fixture_type"].position_prefix == ""
