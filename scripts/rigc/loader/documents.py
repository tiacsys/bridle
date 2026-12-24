# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The document model: mark-aware YAML parsing shared by rig.yml (the
METADATA document) and every content/delta document -- the base
<rigname>.yml and every <rigname>_<variant|rev>.yml fragment all use
the SAME flat top-level shape, with no `rig:` wrapper in either case,
so the same parser serves both.

Line-accurate anchors ride on YAML composer marks: a scalar value's own
start line, a nested mapping's FIRST ENTRY line (one below the key that
introduces it), a sequence item's own line -- proven byte-exact against
the frozen goldens, which this module's diagnostics depend on staying
that way.
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any

import yaml

from ..diag import Diagnostic, LoadError, SourceRef, error


@dataclass(frozen=True)
class Val:
    """A YAML scalar/collection plus its source position. Mappings hold
    {key: Val}, sequences hold [Val]; src carries the VALUE node's own
    start line and the dotted/bracketed key path as the human label.

    text is a scalar exactly as written, and is_string says whether YAML
    itself reads that spelling as a string. The two differ from value for
    a number: an unquoted 010 has the value 8, and an unquoted 1.10 keeps
    its spelling as value but is a float to every other YAML reader."""

    value: Any
    src: SourceRef
    text: str = ""
    is_string: bool = False


#: PyYAML's own reading of an integer, so rigc and every other YAML 1.1
#: consumer of the same file agree on octal (010), sexagesimal (1:30),
#: hexadecimal and binary spellings.
_yaml_int = yaml.SafeLoader("").construct_yaml_int


def _scalar(node: Any, src: SourceRef) -> Any:
    v = node.value
    if node.tag.endswith(":int"):
        try:
            return _yaml_int(node)
        except ValueError as exc:  # an explicit !!int tag on something else
            raise LoadError(error("lang-parse", f"'{v}' is not an integer", (src,))) from exc
    if node.tag.endswith(":bool"):
        return v.lower() in ("true", "yes", "on")
    if node.tag.endswith(":null"):
        return None
    return v


def _walk(node: Any, path: str, fname: str) -> Val:
    src = SourceRef(fname, node.start_mark.line + 1, path)
    if isinstance(node, yaml.MappingNode):
        m = {}
        for k, v in node.value:
            if not isinstance(k, yaml.ScalarNode):
                raise LoadError(
                    error(
                        "lang-parse",
                        "a mapping key must be a plain name, not a list or a mapping",
                        (SourceRef(fname, k.start_mark.line + 1, path),),
                    )
                )
            key = k.value
            m[key] = _walk(v, f"{path}.{key}" if path else key, fname)
        return Val(m, src)
    if isinstance(node, yaml.SequenceNode):
        return Val([_walk(v, f"{path}[{i}]", fname) for i, v in enumerate(node.value)], src)
    return Val(_scalar(node, src), src, text=node.value, is_string=node.tag.endswith(":str"))


def parse_marked(path: str) -> Val:
    """Parse one YAML file into a Val tree with line-accurate marks.

    Returns the file's Val tree; raises LoadError (lang-parse) on an
    unreadable, malformed or empty file -- there is no tree to keep
    collecting findings from."""
    try:
        with open(path) as f:
            root = yaml.compose(f, yaml.SafeLoader)
    except OSError as exc:
        raise LoadError(error("lang-parse", f"cannot read {path}: {exc.strerror}")) from exc
    except UnicodeDecodeError as exc:
        raise LoadError(error("lang-parse", f"cannot read {path}: not a text file")) from exc
    except yaml.YAMLError as exc:
        raise LoadError(_yaml_diagnostic(exc, path)) from exc
    if root is None:
        raise LoadError(
            error("lang-parse", "the YAML document is empty", (SourceRef(path, 1),)),
        )
    return _walk(root, "", path)


def _yaml_diagnostic(exc: yaml.YAMLError, path: str) -> Diagnostic:
    """PyYAML's own account of a syntax error as a lang-parse diagnostic,
    anchored where the parser gave up. An error carrying no position (an
    unprintable character) names the file in the message instead."""
    if isinstance(exc, yaml.MarkedYAMLError) and exc.problem_mark is not None:
        what = ", ".join(part for part in (exc.context, exc.problem) if part)
        return error(
            "lang-parse",
            f"YAML syntax error: {what}",
            (SourceRef(path, exc.problem_mark.line + 1),),
        )
    return error("lang-parse", f"YAML syntax error in {path}: {exc}")


def as_mapping(v: Val, what: str) -> dict[str, Val]:
    """The Val's own value as a mapping; raises LoadError (lang-schema)
    when it is not one, since nothing below it can be looked up."""
    if not isinstance(v.value, dict):
        raise LoadError(error("lang-schema", f"{what} must be a mapping", (v.src,)))
    return v.value


def as_sequence(v: Val, what: str) -> list[Val]:
    """The Val's own value as a list; raises LoadError (lang-schema) when
    it is not one. A key left without a value (every entry under it
    commented out) reads as null and is refused too: silence there would
    hide a rig that lost its content."""
    if not isinstance(v.value, list):
        hint = " -- write [] for an empty list" if v.value is None else ""
        raise LoadError(error("lang-schema", f"{what} must be a list{hint}", (v.src,)))
    return v.value


def as_text(v: Val, what: str) -> str:
    """The Val's own value as the text of a name, a reference or a token;
    raises LoadError (lang-schema) for a list, a mapping or a missing
    value. A number is allowed, so an instance may be called 3."""
    if v.value is None or isinstance(v.value, (dict, list)):
        got = "empty"
        if v.value is not None:
            got = "a list" if isinstance(v.value, list) else "a mapping"
        raise LoadError(
            error("lang-schema", f"{what} must be a single value, but is {got}", (v.src,))
        )
    return str(v.value)


def require(mapping: Val, key: str, ctx: str) -> tuple[Val | None, list[Diagnostic]]:
    """A required key's Val, or a lang-schema diagnostic naming what is
    missing. Diagnostics are always returned rather than raised, so a
    caller can keep collecting further findings after a missing key.

    Returns (value, diagnostics): the key's Val, or None beside the
    single missing-key error."""
    m = as_mapping(mapping, ctx)
    if key not in m:
        return None, [
            error("lang-schema", f"{ctx}: required key '{key}' is missing", (mapping.src,))
        ]
    return m[key], []


def content_file_name(rig_name: str) -> str:
    """<rigname>.yml -- CONSTRUCTED from the rig's own name:, never
    parsed from the folder it happens to live in."""
    return f"{rig_name}.yml"
