#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Show the messages of the telemetry sample.

Reads the console output of the sample from standard input. Needs the Python
package cbor2.
"""

import argparse
import contextlib
import struct
import sys

import cbor2

PREFIX = "telemetry: "
CODES = {"i16": "h", "i32": "i", "f32": "f"}


def show_block(group, at, period, data):
    """Print the time and the last sample of a block."""
    channels = group["channels"]
    code = CODES[group["type"]]
    values = struct.unpack(f"<{len(data) // struct.calcsize(code)}{code}", data)
    count = len(values) // len(channels)
    texts = [
        f"{channel['name']} {raw * channel['scale'] + channel['offset']:.2f} {channel['unit']}"
        for channel, raw in zip(channels, values[-len(channels) :], strict=True)
    ]
    last = (at + (count - 1) * period) / 1e6
    print(f"{last:10.3f} s  {group['name']}, {count} samples: {', '.join(texts)}")


def show(message, groups):
    """Print one message, and return the known groups."""
    kind, *items = message
    if kind == 0:
        hello = items[0]
        groups = hello["groups"]
        names = ", ".join(group["name"] for group in groups)
        print(f"{hello['now'] / 1e6:10.3f} s  hello from {hello['device']}: {names}")
        for _, at, source, name, value in hello["states"]:
            print(f"{at / 1e6:10.3f} s  {source} {name}: {value}")
    elif kind == 1 and items[3] == 0:
        group, at, period, _, data = items
        show_block(groups[group], at, period, data)
    elif kind == 2:
        at, source, name, value = items
        print(f"{at / 1e6:10.3f} s  {source} {name}: {value}")
    elif kind == 3:
        first, last, group, count = items
        what = "events" if group is None else f"samples of {groups[group]['name']}"
        print(f"{first / 1e6:10.3f} s  lost {count} {what} until {last / 1e6:.3f} s")
    return groups


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--output", type=argparse.FileType("wb"), help="save a recording")
    args = parser.parse_args()

    groups = []
    for line in sys.stdin:
        _, found, digits = line.rstrip().partition(PREFIX)
        if not found:
            continue
        data = bytes.fromhex(digits)
        if args.output:
            args.output.write(data)
        groups = show(cbor2.loads(data), groups)


if __name__ == "__main__":
    with contextlib.suppress(KeyboardInterrupt):
        main()
