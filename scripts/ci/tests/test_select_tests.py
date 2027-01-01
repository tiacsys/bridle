# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Tests of the test selection. They need no build and no toolchain.

Run them with: python3 -m pytest scripts/ci/tests
"""

import json
import subprocess
import sys
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[1] / "select_tests.py"

KNOB = """\
common:
  tags: gui
  platform_allow: native_sim native_sim/native/64
tests:
  knob: {}
  knob.fast:
    extra_configs:
      - CONFIG_FAST=y
"""

DOOR = """\
tests:
  door:
    tags:
      - basic
  door.board:
    tags: basic
    platform_allow:
      - qemu_cortex_m3
"""


@pytest.fixture(name="repo")
def fixture_repo(tmp_path):
    write(tmp_path, "tests/knob/tests.yaml", KNOB)
    write(tmp_path, "tests/knob/src/main.c", "")
    write(tmp_path, "tests/door/tests.yaml", DOOR)
    write(tmp_path, "subsys/knob.c", "")
    git(tmp_path, "init", "--quiet")
    commit(tmp_path)
    return tmp_path


def write(repo, path, text):
    (repo / path).parent.mkdir(parents=True, exist_ok=True)
    (repo / path).write_text(text, encoding="utf-8")


def git(repo, *args):
    subprocess.run(
        [
            "git",
            "-c",
            "user.name=test",
            "-c",
            "user.email=test@example.com",
            "-c",
            "commit.gpgsign=false",
            *args,
        ],
        cwd=repo,
        check=True,
    )


def commit(repo):
    git(repo, "add", "--all")
    git(repo, "commit", "--quiet", "--message", "change")


def run(repo, *args, base="HEAD^"):
    return subprocess.run(
        [sys.executable, str(SCRIPT), "--base", base, "-T", "tests", "-T", "missing", *args],
        cwd=repo,
        capture_output=True,
        text=True,
        check=False,
    )


def change(repo, path, text, *args):
    write(repo, path, text)
    commit(repo)
    result = run(repo, *args)
    assert result.returncode == 0, result.stderr
    return result.stdout.split()


def test_basic_set_always_runs(repo):
    assert change(repo, "subsys/knob.c", "int x;") == ["door"]


def test_changed_folder_runs_completely(repo):
    assert change(repo, "tests/knob/src/main.c", "int x;") == ["door", "knob", "knob.fast"]


def test_changed_basic_test_runs_once(repo):
    assert change(repo, "tests/door/src/main.c", "int x;") == ["door"]


def test_documentation_does_not_count(repo):
    assert change(repo, "tests/knob/README.rst", "Knob") == ["door"]


def test_changed_scenario_runs_alone(repo):
    text = KNOB.replace("FAST=y", "FAST=n")
    assert change(repo, "tests/knob/tests.yaml", text) == ["door", "knob.fast"]


def test_changed_common_part_runs_all(repo):
    text = KNOB.replace("common:", "common:\n  timeout: 5")
    assert change(repo, "tests/knob/tests.yaml", text) == ["door", "knob", "knob.fast"]


def test_changed_tag_does_not_count(repo):
    assert change(repo, "tests/knob/tests.yaml", KNOB.replace("gui", "gui slow")) == ["door"]


def test_deleted_folder(repo):
    git(repo, "rm", "-r", "--quiet", "tests/knob")
    commit(repo)
    assert run(repo).stdout.split() == ["door"]


def test_too_many_changed_tests(repo):
    write(repo, "tests/knob/src/main.c", "int x;")
    commit(repo)
    result = run(repo, "--max-total", "2")
    assert result.stdout.split() == ["door", "knob"]
    assert "::warning::" in result.stderr
    assert "knob.fast" in result.stderr


def test_new_scenarios_come_first(repo):
    write(repo, "tests/lamp/tests.yaml", "tests:\n  lamp: {}\n")
    write(repo, "tests/lamp/src/main.c", "")
    assert change(repo, "tests/knob/src/main.c", "int x;", "--max-total", "3") == [
        "door",
        "lamp",
        "knob",
    ]


def test_each_folder_comes_before_variants(repo):
    write(repo, "tests/lamp/tests.yaml", "tests:\n  lamp: {}\n")
    commit(repo)
    write(repo, "tests/lamp/src/main.c", "int x;")
    assert change(repo, "tests/knob/src/main.c", "int x;") == ["door", "knob", "lamp", "knob.fast"]


def test_too_many_basic_tests(repo):
    result = run(repo, "--max-basic", "0", base="HEAD")
    assert result.returncode != 0
    assert "door" in result.stderr


def test_unknown_base(repo):
    assert run(repo, base="nowhere").returncode != 0


def test_json_file(repo):
    write(repo, "tests/knob/src/main.c", "int x;")
    commit(repo)
    assert run(repo, "--max-total", "2", "--json", "selection.json").returncode == 0

    report = json.loads((repo / "selection.json").read_text(encoding="utf-8"))
    commits = subprocess.run(
        ["git", "rev-parse", "HEAD", "HEAD^"], cwd=repo, capture_output=True, text=True, check=True
    ).stdout.split()
    platform = "native_sim/native/64"
    assert report == {
        "format": 1,
        "head_commit": commits[0],
        "base_commit": commits[1],
        "limit_images": 2,
        "selected": [
            {"scenario": "door", "platform": platform, "reason": "basic"},
            {"scenario": "knob", "platform": platform, "reason": "changed"},
        ],
        "left_out": [{"scenario": "knob.fast", "platform": platform, "reason": "limit"}],
    }


def test_json_file_with_unknown_head(repo):
    assert run(repo, "--json", "x.json", "--head", "nowhere", base="HEAD").returncode != 0
