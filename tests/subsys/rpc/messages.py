#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Make examples of all messages of the RPC service, and compare each one with the schema.

The description in the examples is the one of the groups in src/services.c. See README.rst.
"""

import argparse
import json
import struct
import sys
import textwrap
from pathlib import Path
from zlib import crc32

import cbor2

HERE = Path(__file__).resolve().parent
SCHEMA = HERE.parents[2] / "subsys" / "rpc" / "rpc.cddl"

HEADER = """\
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0
#
# messages.py made this file from rpc.cddl, do not edit it. Each line is one message:
#
#   dialog or single, direction, name, message in hex
#
# The direction is > for a message to the device. The lines with "dialog" are one session with the
# firmware of this test, in this order. The other lines are independent of each other.
"""

OPEN, HELLO, CALL, RESULT, ERROR, DESCRIBE, DESCRIPTION, ALIVE, BYE, EVENT = range(10)

BOOT = 0x123456789ABC

SESSION_HEADER = """\
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0
#
# messages.py made this file, do not edit it. The documentation shows it.

"""


class F32:
    """A floating-point number with 32 bits. cbor2 gives it to the function default()."""

    def __init__(self, value):
        self.value = value


def encode(message):
    """Encode as the device does: the shortest integers, and floats with 32 bits."""

    def default(encoder, value):
        encoder.write(b"\xfa" + struct.pack(">f", value.value))

    return cbor2.dumps(message, default=default)


def param(name, kind, unit, text, **more):
    order = ("min", "max", "default")
    return {
        "name": name,
        "type": kind,
        "unit": unit,
        "help": text,
        **{key: more[key] for key in order if key in more},
    }


def field(name, kind, unit, text):
    return {"name": name, "type": kind, "unit": unit, "help": text}


def method(name, access, text, params=(), result=()):
    return {
        "method": name,
        "access": access,
        "help": text,
        "params": list(params),
        "result": list(result),
    }


# The linker sorts the groups and the methods by name.
ITEMS = [
    {"group": "heater", "help": "Keeps the block at a temperature"},
    method("off", "controls", "Switch the heater off"),
    method(
        "set",
        "controls",
        "Set the target and switch the heater on",
        [param("target", "f32", "°C", "Temperature to hold", min=F32(4.1), max=F32(95.3))],
    ),
    method(
        "state",
        "reads",
        "Read the state",
        [],
        [
            field("temperature", "f32", "°C", "Measured temperature"),
            field("target", "f32", "°C", "Target, or no value"),
            field("on", "bool", "", "The heater holds the target"),
            field("fault", "text", "", "Fault, or no value"),
        ],
    ),
    {"group": "script", "help": "Runs scripts"},
    method(
        "start",
        "controls",
        "Start a script",
        [
            # The size of an array for a text is a limit too.
            param("name", "text", "", "Name of the script", min=0, max=15),
            # The largest number of values is CONFIG_RPC_VALUES_MAX.
            param(
                "values",
                "values",
                "",
                "Values for the parameters of the script",
                min=0,
                max=16,
                default={},
            ),
        ],
        [field("run", "u32", "", "Number of the run")],
    ),
    method("stop", "always", "Stop the script"),
    method(
        "write",
        "controls",
        "Send a part of a script",
        [
            param("offset", "u32", "bytes", "Place of the part"),
            param("data", "bytes", "", "The bytes of the part", min=1, max=64),
        ],
    ),
    {"group": "types", "help": "All types of values"},
    method(
        "echo",
        "reads",
        "Return the parameters",
        [
            param("flag", "bool", "", "A switch", default=True),
            param("i32", "i32", "ms", "32 bits", min=-5, max=5, default=-1),
            param("u32", "u32", "", "32 bits", default=4294967295),
            param("i64", "i64", "", "64 bits", default=0),
            param("f32", "f32", "ml/s", "Real", min=F32(0), max=F32(2.5), default=F32(0.5)),
            param("text", "text", "", "Text", min=0, max=20, default="none"),
            param("array", "text", "", "Short text", min=0, max=7, default=""),
            param("bytes", "bytes", "", "Bytes", min=0, max=32, default=b""),
        ],
        [
            field("flag", "bool", "", "A switch"),
            field("i32", "i32", "ms", "32 bits"),
            field("u32", "u32", "", "32 bits"),
            field("i64", "i64", "", "64 bits"),
            field("f32", "f32", "ml/s", "Real"),
            field("text", "text", "", "Text"),
            field("array", "text", "", "Short text"),
            field("bytes", "bytes", "", "Bytes"),
        ],
    ),
    method(
        "large",
        "reads",
        "Return too much",
        [],
        [field("bytes", "bytes", "", "Too many bytes")],
    ),
    # The description of types.wide does not fit into a message.
    None,
]


class Dialog:
    """One session with the device."""

    def __init__(self):
        self.lines = []
        self.id = 0

    def to(self, name, message):
        self.lines.append(("dialog", ">", name, message))

    def back(self, name, message):
        self.lines.append(("dialog", "<", name, message))

    def call(self, name, target, params, result):
        self.id += 1
        self.to(name, [CALL, self.id, *target.split("."), params])
        self.back(f"{name}_result", [RESULT, self.id, result])

    def fail(self, name, target, params, code, reason, wrong=None):
        self.id += 1
        self.to(name, [CALL, self.id, *target.split("."), params])
        self.back(f"{name}_error", [ERROR, self.id, code, reason, wrong])


def hello(items, **changes):
    content = {
        "version": 1,
        "device": "test device",
        # From the file VERSION
        "app": "1.2.3",
        "session": [BOOT, 1],
        "resumed": False,
        "checksum": crc32(b"".join(item for item in items if item is not None)),
        "items": len(items),
        "size": 1024,
        "interval": 100,
        "missed": 3,
        "claim": None,
    }
    return [HELLO, {**content, **changes}]


def dialog(items):
    d = Dialog()
    d.to("open", [OPEN, {"version": 1, "client": "example"}])
    d.back("hello", hello(items))
    for index, item in enumerate(items):
        d.id += 1
        d.to(f"describe_{index}", [DESCRIBE, d.id, index])
        if item is None:
            reason = "The description of types.wide is too large"
            d.back(f"description_{index}_error", [ERROR, d.id, 12, reason, None])
        else:
            d.back(f"description_{index}", [DESCRIPTION, d.id, item])
    d.to("alive", [ALIVE])
    d.back("alive_answer", [ALIVE])

    d.call("set_integer", "heater.set", {"target": 37}, {})
    d.call("set_float64", "heater.set", {"target": 37.5}, {})
    d.call("set_float32", "heater.set", {"target": F32(37.5)}, {})
    state = {"temperature": F32(21.5), "target": F32(37.5), "on": True, "fault": None}
    d.call("state", "heater.state", {}, state)
    d.call("off", "heater.off", {}, {})
    d.call("state_off", "heater.state", {}, {**state, "target": None, "on": False})
    d.call(
        "defaults",
        "types.echo",
        {},
        {
            "flag": True,
            "i32": -1,
            "u32": 4294967295,
            "i64": 0,
            "f32": F32(0.5),
            "text": "none",
            "array": "",
            "bytes": b"",
        },
    )
    types = {
        "flag": False,
        "i32": 5,
        "u32": 0,
        "i64": -1234567890123,
        "f32": F32(2.5),
        "text": "7 µl",
        "array": "1234567",
        "bytes": b"\x00\x01\xff",
    }
    # The order of the parameters is free.
    d.call("all_types", "types.echo", dict(reversed(types.items())), types)
    values = {"volume": 2.5, "cycles": 3, "label": "test", "dry": True}
    d.call("start", "script.start", {"name": "assay", "values": values}, {"run": 1})
    d.call("start_defaults", "script.start", {"name": "assay"}, {"run": 2})
    d.call("write", "script.write", {"offset": 0, "data": b"function main()\n"}, {})

    d.fail("no_method", "heater.boil", {}, 5, "There is no method heater.boil")
    d.fail("missing", "heater.set", {}, 6, "A parameter is missing", "target")
    d.fail("unknown", "heater.off", {"now": True}, 6, "Unknown parameter", "now")
    d.fail("wrong_type", "heater.set", {"target": "37"}, 6, "This is not a number", "target")
    d.fail("range", "heater.set", {"target": 96}, 7, "The value is outside of the limits", "target")
    d.fail("not_found", "script.start", {"name": "x"}, 9, "There is no script x", "name")
    write = {"offset": 0, "data": b"end\n"}
    d.fail("bad_state", "script.write", write, 10, "The next offset is 16", "offset")
    d.fail("failed", "heater.set", {"target": 66}, 11, "The sensor is broken")
    d.fail("too_large", "types.large", {}, 12, "The result is too large")

    claim = {"reason": "script assay, run 3", "free": "script"}
    d.back("claim_taken", [EVENT, "rpc", "claim", claim])
    d.fail("busy", "heater.off", {}, 8, claim["reason"])
    d.call("stop_always", "script.stop", {}, {})
    d.back("claim_released", [EVENT, "rpc", "claim", None])

    d.to("bye", [BYE])
    d.back("bye_answer", [BYE])
    return d.lines


def single(items):
    claim = {"reason": "update of the firmware", "free": None}
    # Not each application has a version.
    resumed = hello(items, resumed=True, claim=claim)
    del resumed[1]["app"]
    return [
        ("single", ">", "open_resume", [OPEN, {"version": 1, "client": "x", "resume": [BOOT, 1]}]),
        ("single", "<", "hello_resumed", resumed),
        ("single", "<", "malformed", [ERROR, None, 1, "Not a message", None]),
        ("single", "<", "version", [ERROR, None, 2, "The device has version 1", None]),
        (
            "single",
            "<",
            "refused",
            [ERROR, None, 3, "Another client can come back for 240 ms", None],
        ),
        ("single", "<", "closed", [ERROR, None, 4, "Send open first", None]),
        (
            "single",
            "<",
            "other_event",
            [EVENT, "script", "stopped", {"line": 12, "function": "main"}],
        ),
    ]


def make():
    items = [None if item is None else encode(item) for item in ITEMS]
    lines = dialog(items) + single(items)
    return [(*line[:3], encode(line[3])) for line in lines]


def text(messages):
    lines = [f"{kind} {way} {name} {data.hex()}\n" for kind, way, name, data in messages]
    return HEADER + "\n" + "".join(lines)


def notation(value):
    """Write a value in the notation of CBOR."""
    if isinstance(value, F32):
        return notation(value.value)
    if isinstance(value, bytes):
        return f"<< {notation(cbor2.loads(value))} >>"
    if isinstance(value, list):
        return f"[{', '.join(notation(item) for item in value)}]"
    if isinstance(value, dict):
        return f"{{{', '.join(f'{notation(key)}: {notation(value[key])}' for key in value)}}}"
    return json.dumps(value, ensure_ascii=False)


def session():
    """Return a part of the dialog for the documentation."""
    items = [None if item is None else encode(item) for item in ITEMS]
    messages = {name: (way, message) for _, way, name, message in dialog(items)}
    names = ("open", "describe_0", "set_float64", "range", "alive", "bye")
    answers = ("hello", "description_0", "set_float64_result", "range_error")
    answers += ("alive_answer", "bye_answer")
    lines = []
    for pair in zip(names, answers, strict=True):
        for name in pair:
            way, message = messages[name]
            # A key and its value stay together.
            line = f"{way} {notation(message)}".replace(": ", ":\0")
            wrapped = textwrap.fill(
                line,
                width=92,
                subsequent_indent=" " * 7,
                break_long_words=False,
                break_on_hyphens=False,
            )
            lines.append(wrapped.replace("\0", " "))
        lines.append("")
    return SESSION_HEADER + "\n".join(lines)


def compare(messages, zcbor_folder):
    """Compare each message with the schema. An error ends the program."""
    sys.path.insert(0, str(zcbor_folder))
    from zcbor.zcbor import DataTranslator

    # The prelude has the standard types of CDDL, for example "null".
    files = (SCHEMA, zcbor_folder / "zcbor" / "prelude.cddl")
    schema = "\n".join(file.read_text(encoding="utf-8") for file in files)
    types = DataTranslator.from_cddl(schema, 64).my_types
    for _, way, name, data in messages:
        try:
            types["to_device" if way == ">" else "from_device"].validate_str(data)
        except Exception as error:
            sys.exit(f"{name} does not match the schema: {error}")
        if data[0] == 0x83 and data[1] == DESCRIPTION:
            types["item"].validate_str(cbor2.loads(data)[2])


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--zcbor", type=Path, required=True, help="folder of the module zcbor")
    parser.add_argument("--check", action="store_true", help="only compare the files")
    args = parser.parse_args()

    messages = make()
    compare(messages, args.zcbor)
    # The documentation shows session.txt.
    for name, content in (("messages.txt", text(messages)), ("session.txt", session())):
        file = HERE / name
        if not args.check:
            file.write_text(content, encoding="utf-8")
        elif file.read_text(encoding="utf-8") != content:
            sys.exit(f"{name} is old, make it again")
    print(f"{len(messages)} messages match the schema")


if __name__ == "__main__":
    main()
