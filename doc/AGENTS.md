<!--
SPDX-FileCopyrightText: 2026 TiaC Systems
SPDX-License-Identifier: Apache-2.0
-->

# Documentation

The complete rules are in `doc/bridle/doc_styleguide.rst`. These are the ones that are missed most:

- **One sentence per line.** Do not break a line inside a sentence, however long it is.
  Zephyr's limit of 100 characters does not apply.
- **Headings use sentence case**, and there is always text between two headings.
- **Never write a web address into a page.** Define the link in `doc/bridle/links.txt`, and use its
  name in the page, for example `` `Zephyr repository`_ ``.
- **For an issue or pull request of Bridle, write** `` :github:`580` ``, not a link.
- **A new file that is only included by other pages ends with `.rsti`.** Such files with another
  ending exist, leave them as they are.
- Link to a file in Bridle with `:bridle_file:`, and to a page of Zephyr with
  `:external+zephyr:ref:`.

Pages about a board, a shield or a sample are not here, but in the folder `doc/` or in `README.rst`
next to its code. The rules above apply there, too.

## Check your change

- **A small change in a `.rst` file:** the compliance check is enough, see "Before a pull request"
  in the top-level `AGENTS.md`. It does not look into `.rsti` and `.txt` files.
- **Everything else**, for example new pages, links, labels, or a change in `.rsti` and `.txt`
  files: also build the documentation, see `doc/bridle/doc_build.rst`. Warnings are errors there. A build
  needs a lot of time and memory, so ask your user first, or say that you did not build it.
