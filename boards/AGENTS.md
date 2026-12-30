<!--
SPDX-FileCopyrightText: 2026 TiaC Systems
SPDX-License-Identifier: Apache-2.0
-->

# Boards and shields

- **Boards from Zephyr are extended, not copied.** The extension is a variant with the name `bbe`
  (Bridle board extension), for example `arduino_zero/samd21g18a/bbe`.
- **Take the newest similar board or shield as a model.** Find it with
  `git log --diff-filter=A --format='%h %ad %s' -10 -- 'boards/**/board.yml'` or
  `'boards/**/Kconfig.shield'`. Old ones can differ from what is wanted today.
- **Do not guess hardware facts**, such as pins, polarity, addresses and clocks. Take them from the
  schematic or data sheet, and name the source in the commit. If you do not have it, ask.
- **Never write that a board was tested if it was only built.** List the boards on which somebody
  has really tried it in the commit message, as in `git log -1 a5f1a1c8`.

## A new board or shield is also listed elsewhere

Search for the name of a similar one, and look at each place:

    git grep -l <name of a similar board> -- ':!boards'

These are typical places:

- `CODEOWNERS`
- `doc/bridle/app_boards.rst`, `doc/bridle/shortcuts.txt` and `doc/bridle/links.txt`
- `tests.yaml` of samples and tests that should build for it, and `zephyr/alt-config`
- `doc/bridle/includes/tests_board_rows.txt`
- `snippets/usb-console` and its test in `tests/snippets`, if the board uses this snippet
- `tests/quarantine.yaml`, if a suite does not work on the board

## Check your change

- **Board:** build at least `bridle/samples/helloshell` for it.
- **Shield:** add it to the build, otherwise nothing of it is compiled. Do this for each board that
  it supports. If there are many, choose one of each family, and say which:

      west build -b <board> --shield <shield> bridle/samples/helloshell
