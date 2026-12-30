<!--
SPDX-FileCopyrightText: 2026 TiaC Systems
SPDX-License-Identifier: Apache-2.0
-->

# Tests and samples

- **The file is called `tests.yaml`**, for tests and for samples. Do not look for `testcase.yaml` or
  `sample.yaml`, and do not create them.
- **Always give Twister a folder and a platform.** Run it in the workspace:

      west twister -p <platform> -T bridle/tests/<folder> \
        --quarantine-list bridle/tests/quarantine.yaml

  With `-G` instead of `-p`, it uses all integration platforms of the suite.
- **Check the size of a run first**, above all with `-G`. Add `--dry-run -O <temporary folder>` to
  the command, then count what is left to build:

      python3 -c "import json, sys; print(sum(s.get('status') != 'skipped'
        for s in json.load(open(sys.argv[1]))['testsuites']))" <temporary folder>/testplan.json

  `--list-tests` only counts the scenarios, not the boards. A suite with 200 scenarios can build more
  than 1000 configurations.
- Use a time limit for a first run: `timeout 900 west twister ...`
- **For the suites in `tests/shields`**, exclude a platform in `tests/quarantine.yaml`, not with
  `platform_exclude` in the `common` section.

## What CI runs

| When | What |
|---|---|
| a pull request is ready | only the suites in `.github/workflows/qa-acceptance.yml`, only CMake, no build |
| every night, on `main` | tests with the tag `bridle`, `sc18is604` or `zephyr`, samples with `bridle` or `zephyr` |

So a mistake can pass the pull request and appear on `main` the next night. Build and run the
affected suites yourself, and give a new suite one of these tags.

**CI never runs `tests/shields/grove_btn` and `tests/shields/grove_led`**, because they are too big.
If you change them or their shields, run them for a few boards.

A new suite runs in pull requests only if you add it to `qa-acceptance.yml`, with a line
`--testsuite-root`. Do this only for short and important suites, and say so in the pull request.

## A new test

- Look at a suite next to it, and use the same structure.
- Check that the test fails without your change.
- If a test cannot run here, for example because it needs a board, say so. Do not weaken the test.
