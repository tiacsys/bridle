#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Select the tests for a pull request, so that its test time stays constant.

The selection has two parts:

- the basic set: all scenarios with the tag "basic"
- the scenarios of each folder with a changed file

A folder belongs to the nearest tests.yaml above it. If only tests.yaml has
changed, only the scenarios that differ are selected. Tags do not count as a
difference, and neither does documentation.

The script prints one scenario for each line, for the option --scenario of
Twister. It fails if the basic set is too large. If the selection is too large,
it leaves scenarios out and prints a warning. The nightly run tests them. New
scenarios come first, then one of each changed folder, then the others.

With --json, it also writes the selection and what it left out to a file. The
names of scenarios and platforms there are those of twister.json.
"""

import argparse
import json
import subprocess
import sys
from pathlib import Path, PurePosixPath

import yaml

TESTS_FILE = "tests.yaml"
BASIC_TAG = "basic"


def as_list(value):
    """Twister accepts a list, or a string with spaces between the items."""
    return value.split() if isinstance(value, str) else list(value or [])


def scenarios(text):
    """Return the scenarios of a tests.yaml, each merged with the common part."""
    data = yaml.safe_load(text) or {}
    common = data.get("common") or {}
    result = {}
    for name, own in (data.get("tests") or {}).items():
        own = own or {}
        merged = {}
        for key in common.keys() | own.keys():
            if key in common and key in own:
                merged[key] = [common[key], own[key]]
            else:
                merged[key] = common.get(key, own.get(key))
        merged["tags"] = set(as_list(common.get("tags"))) | set(as_list(own.get("tags")))
        merged["platforms"] = as_list(own.get("platform_allow", common.get("platform_allow")))
        result[name] = merged
    return result


def runs_on(scenario, platform):
    return not scenario["platforms"] or platform in scenario["platforms"]


def without_tags(scenario):
    return {key: value for key, value in (scenario or {}).items() if key != "tags"}


def owner(path, folders):
    """Return the nearest folder above the path that has a tests.yaml."""
    return next((str(p) for p in PurePosixPath(path).parents if str(p) in folders), None)


def select(folders, changed, old_text, platform):
    """Return the basic set and the changed scenarios.

    folders:  folder -> text of its tests.yaml
    changed:  paths of the changed files
    old_text: function, path of a tests.yaml -> its text before the change, or None
    """
    files = {}
    for path in changed:
        folder = owner(path, folders)
        if folder and not path.endswith((".rst", ".rsti", ".md")):
            files.setdefault(folder, set()).add(PurePosixPath(path).name)

    basic, own = [], []
    for folder, text in sorted(folders.items()):
        new = scenarios(text)
        old = {}
        if folder in files:
            old = scenarios(old_text(f"{folder}/{TESTS_FILE}") or "")
        only_scenarios = files.get(folder) == {TESTS_FILE}
        position = 0
        for name, scenario in new.items():
            if not runs_on(scenario, platform):
                continue
            if BASIC_TAG in scenario["tags"]:
                basic.append(name)
            elif folder in files:
                if only_scenarios and without_tags(scenario) == without_tags(old.get(name)):
                    continue
                own.append((name in old, position, name))
                position += 1
    return basic, [name for _, _, name in sorted(own)]


def git(*args):
    return subprocess.run(["git", *args], capture_output=True, text=True, check=False)


def commit(revision):
    result = git("rev-parse", "--verify", f"{revision}^{{commit}}")
    if result.returncode:
        sys.exit(f"error: {result.stderr.strip()}")
    return result.stdout.strip()


def main():
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
        allow_abbrev=False,
    )
    parser.add_argument(
        "-T",
        "--testsuite-root",
        action="append",
        required=True,
        help="folder with tests, a missing folder is not an error",
    )
    parser.add_argument("--base", required=True, help="Git revision to compare with")
    parser.add_argument(
        "--head", default="HEAD", help="Git revision of the change, only for the JSON file"
    )
    parser.add_argument("--json", type=Path, help="write the selection to this file")
    parser.add_argument("--platform", default="native_sim/native/64")
    parser.add_argument("--max-basic", type=int, default=10)
    parser.add_argument("--max-total", type=int, default=20)
    args = parser.parse_args()

    diff = git("diff", "--name-only", "--no-renames", args.base)
    if diff.returncode:
        sys.exit(f"error: {diff.stderr.strip()}")

    folders = {}
    for root in args.testsuite_root:
        for path in Path(root).rglob(TESTS_FILE):
            folders[path.parent.as_posix()] = path.read_text(encoding="utf-8")

    def old_text(path):
        shown = git("show", f"{args.base}:{path}")
        return None if shown.returncode else shown.stdout

    basic, own = select(folders, diff.stdout.splitlines(), old_text, args.platform)

    if len(basic) > args.max_basic:
        sys.exit(
            f"error: {len(basic)} scenarios have the tag '{BASIC_TAG}', "
            f"only {args.max_basic} are allowed: {' '.join(basic)}"
        )

    reasons = {name: "changed" for name in own} | {name: "basic" for name in basic}
    selected = basic + own
    left_out = selected[args.max_total :]
    selected = selected[: args.max_total]
    if left_out:
        print(
            f"::warning::Only the nightly run tests these scenarios, because a pull "
            f"request has a limit of {args.max_total}: {' '.join(left_out)}",
            file=sys.stderr,
        )
    if args.json:

        def entry(name, reason):
            return {"scenario": name, "platform": args.platform, "reason": reason}

        report = {
            "format": 1,
            "head_commit": commit(args.head),
            "base_commit": commit(args.base),
            "limit_images": args.max_total,
            "selected": [entry(name, reasons[name]) for name in selected],
            "left_out": [entry(name, "limit") for name in left_out],
        }
        args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{len(basic)} basic, {len(own)} changed, {len(selected)} selected", file=sys.stderr)
    for name in selected:
        print(name)


if __name__ == "__main__":
    main()
