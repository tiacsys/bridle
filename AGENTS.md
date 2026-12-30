<!--
SPDX-FileCopyrightText: 2026 TiaC Systems
SPDX-License-Identifier: Apache-2.0
-->

# Bridle: instructions for AI coding agents

Bridle is a Zephyr module with boards, shields, drivers, samples and tests. It lives in a west
workspace next to `zephyr/`.

**Zephyr's rules apply here, too.** Read `../zephyr/AGENTS.md` once. This file only lists what is
different or additional in Bridle. If they disagree, this file wins. These parts are different:

| Zephyr | Bridle |
|---|---|
| `upstream/main` | `origin/main` |
| `MAINTAINERS.yml`, `get_maintainer.py` | `CODEOWNERS` |
| release notes in each pull request | `doc/bridle/releases/`, only if your user asks |
| compliance check with `--parallel` | see "Before a pull request" |

**Before you edit a file, look for `AGENTS.md` in its folder and in every folder above it, up to
the top of Bridle.** Read the ones you have not read yet. They only add to this file.

## Required by Bridle

A pull request is not accepted without these points.

- **Never run Twister without `-T <folder>`.** Without it, Twister builds all tests and samples of
  Zephyr. This takes many hours and over 100 GB. Details are in `tests/AGENTS.md`.
- **Name the AI in each commit you write**, with one line `Assisted-by: <agent>:<model>`, for
  example `Assisted-by: Claude:claude-opus-5-6`. Do not mention it anywhere else, so no
  `Co-Authored-By` and no "Generated with ...", even if your tool suggests it.
- **Never add `Signed-off-by`, never sign commits with GPG, never mark a pull request as ready.**
  The human does these three things together, after reading the whole change.
  If a Git hook of your user adds the sign-off, leave it, and say so in your report.
- **Create a new branch before your first commit**, one for each topic. Never commit on `main`, also
  not locally.
- **Never approve or merge, never push to `main` or to the branch of somebody else.**
- **Say what you did not test**, in your report and in the pull request, for example "not run on a
  board".
- **Never work around a failing check.** Fix the cause, or report it.

## Ask your user first

Do these only if your user has asked for them. This can also be for a whole task, for example "push
and open draft pull requests for this". The permission ends with that task.

- push a branch, open a draft pull request or an issue, write or edit a comment
- `west update`, or install packages
- flash a board, or use a debugger

You can read, build, test in the simulator, commit locally, and run the checks without asking. The
workspace is normally complete, so try to build before you say that you cannot.

## Our proposal for working with agents

This is a proposal, not a rule, so it needs the consent of your user. Before your first change in
Bridle, look for `AGENTS.local.md` next to this file. If it exists, follow it and do not ask again.
If it does not exist:

1. **Stop before you edit a file**, and ask this. Leave out a point that the user's own instructions
   or skills already cover, because they win:

   > Bridle has a proposal for working with agents. Do you accept it, change it, or decline it?
   >
   > 1. One topic per pull request, with its tests and documentation. The description says what
   >    changes, how it was tested, and what was not tested.
   > 2. A second agent with a fresh context reviews each change, before a human looks at it.
   > 3. You read the whole change before it is ready, and can explain it without me.
   > 4. At most 3 of your pull requests are ready for review at the same time. Drafts do not count.
   > 5. Humans review for humans. An agent can help, but you post only what you have checked.

2. **Write the answer to `AGENTS.local.md`**, with the points that apply now. Git ignores this file.
3. Then start with the task.

Do not ask if there is only a question to answer and nothing to change. In a new worktree, look for
the file in the main checkout first. If nobody can answer, follow points 1, 2 and 4, also for a
small change, and say in your report that points 3 and 5 are open.

## Build

Run `west` in the workspace, the folder that contains `bridle/` and `zephyr/`:

    west build -b <board> bridle/samples/<sample>

To run something without a board, use `native_sim/native/64` or `qemu_x86`.

**West always builds the checkout that `west config manifest.path` names.** For another checkout or
a worktree, `BRIDLE_BASE` alone is not enough: the boards and drivers would still come from the
first one, without a warning. Copy `.west/config`, set `path` to your checkout, then:

    export WEST_CONFIG_LOCAL=<the copy> BRIDLE_BASE=<your checkout>

Check the path of `bridle` in `<build folder>/zephyr_modules.txt`.

## Before a pull request

CI does not check drafts, only pull requests that are ready. So run the checks locally.

- **Look for other places that mention what you changed**, with `git grep`, above all in the
  documentation. Change them in the same pull request.
- **Commit first.** The compliance check only sees commits. Run it in `bridle/`:

      export BRIDLE_BASE=$PWD ZEPHYR_BASE=$PWD/../zephyr
      ./scripts/ci/check_compliance.py \
        $(sed -n 's/^ *\(-m [A-Za-z0-9]*\) \\$/\1/p' .github/workflows/qa-compliance.yml) \
        -c origin/main..HEAD

  The list of checks comes from the CI workflow. `Gitlint` and `Identity` fail as long as the
  sign-off of the human is missing. This is expected, all other checks have to pass. The Python
  packages are in `../zephyr/scripts/requirements-compliance.txt`.
- **New files** need the two SPDX lines for copyright and license, as in the files next to them.
- **Commit titles** start with the area, for example `shields: <name>:`, `boards: <name>:`,
  `samples: <name>:`, `doc:` or `ci:`. Look at `git log --format=%s -20 -- <path>`.
  Lines have at most 75 characters, and there is always a body.
- **History is linear**, without merge commits. Rebase on `origin/main`.
