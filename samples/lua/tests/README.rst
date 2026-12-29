.. _lua-tests-sample:

Lua's Own Tests
###############

Run the tests of the Lua project on your board, all of them or one at a time.

Overview
********

The firmware contains the test files of the Lua sources, folder
:file:`testes/`, without changes. A shell command runs them:

``lua_test list``
   List the tests.

``lua_test run <name>``
   Run one test and show its output.

``lua_test run all``
   Run all tests. Show only the result of each test and a summary.

Each test runs in a new Lua state with an empty heap, on its own thread. Thus a
failed test has no effect on the next test. Each result has the highest heap use
of the test.

The sample uses only the :ref:`Lua library <script_howto_lua_library>`. The test
files need a few things that the library does not have. The sample adds them
in :file:`src/run.c`:

* ``require()`` for the open libraries and for the embedded files, with
  ``package.loaded`` and ``package.preload``.
* ``os.clock()``, ``os.time()``, ``os.getenv()`` and ``os.setlocale()``.
* ``io.stderr:write()``. There is no other function of ``io``.

The sample also sets ``_port``, ``_soft`` and ``_nomsg`` to ``true``. With
these values, the test files leave out parts that are not portable or that need
much time or memory.

The file :file:`prj.conf` sets ``CONFIG_LUA_COMPAT=y``, because the tests expect
a default build of Lua. For example, ``goto`` uses ``global`` as a name.

Origin of the test files
************************

The test files are a part of Lua, Copyright (C) 1994-2026 Lua.org, PUC-Rio, and
have the MIT license. They come from the repository `tiacsys/lua`_, which
``west update lua`` fetches. The license text is at the end of the file
:file:`lua.h` in this repository. The firmware of this sample contains the test
files. If you give the firmware to others, include the copyright notice and the
license text.

.. _`tiacsys/lua`: https://github.com/tiacsys/lua

Results
*******

The file :file:`testes/all.lua` runs all other files and uses files of the host.
It is not in the firmware. The command ``lua_test run all`` does its work.

Files that leave out parts
==========================

A passed file did not always test all of its content. This section names the
files that leave out parts.

The sample does not run these files, because nothing is left of them. It reports
them as skipped:

* ``api``, ``code`` and ``memerr`` need the test build of Lua, which has a
  library ``T`` for the internals.
* ``big`` and ``main`` return at once because of ``_soft`` or ``_port``.

These files can pass, but they leave out parts:

* Parts that need ``T``: ``calls``, ``coroutine``, ``cstack``, ``events``,
  ``gc``, ``gengc``, ``locals``, ``sort`` and ``strings``.
* Parts that ``_soft`` or ``_port`` switch off, or make smaller:
  ``constructs``, ``coroutine``, ``gc``, ``math``, ``pm``, ``sort``,
  ``strings`` and ``verybig``. ``verybig`` leaves out its large programs.
* ``bitwise`` leaves out its checks with large floats. They need floats and
  integers with more bits.
* ``literals`` leaves out its checks of the decimal point of other locales,
  because ``os.setlocale()`` returns ``nil`` for them.
* ``heavy`` has seven parts, and the Lua sources run only one of them. The other
  six are comments.

Some other passes also say little:

* ``bwcoercion`` and ``tracegc`` are helper modules for other files. A pass only
  means that they load.
* The part of ``heavy`` that runs fills a table until Lua reports an error. Thus
  it passes with a small and with a large heap.
* ``events`` expects a file in ``io.stdin``. Here the value is ``nil``, and one
  check of ``rawlen()`` uses this value.

Tests that fail
===============

These tests do not fit the library:

.. list-table::
   :header-rows: 1
   :widths: 15 85

   * - Test
     - Reason
   * - ``attrib``
     - It tests ``require()`` and the library ``package`` with files.
   * - ``db``
     - It needs a userdata value from the library ``io``.
   * - ``errors``
     - It examines error messages that name functions and values of ``io``.
   * - ``files``
     - It tests the libraries ``io`` and ``os``.
   * - ``nextvar``
     - It uses ``io.stdin`` as an example of a userdata value.
   * - ``strings``
     - It uses ``io.stdin`` as an example of a userdata value.

These reasons are the only differences in ``db``, ``errors``, ``nextvar`` and
``strings``. To find this out, we ran changed copies of these files, without the
reason.

Memory
******

The table ``needs`` in :file:`src/main.c` has the heap that each test needs. The
values are measured, with a margin. The sample skips a test if its heap is
smaller. If a test still ends with ``not enough memory``, the sample also reports
it as skipped, with this text in the line.

.. list-table::
   :header-rows: 1

   * - Target
     - Heap
     - Skipped because of memory
   * - |zephyr:board:native_sim|
     - 128 MB
     - none
   * - |zephyr:board:mps2|
     - 3 MB
     - ``coroutine``, ``cstack``, ``gc``, ``locals``

For another board, set ``CONFIG_SAMPLE_LUA_TESTS_HEAP_SIZE`` in a file
:file:`boards/<board>.conf`. The default is 192 KB. The thread of a test has a
stack of 200 KB, see ``CONFIG_SAMPLE_LUA_TESTS_STACK_SIZE``.

.. note::

   On a 32-bit target, ``sys_heap`` manages only 256 KB if
   ``CONFIG_SYS_HEAP_SMALL_ONLY`` is set. Zephyr selects this option by default
   for a target with little RAM, and also on |zephyr:board:native_sim|. For a
   larger heap, set ``CONFIG_SYS_HEAP_AUTO=y``.

Requirements
************

With a heap of 3 MB, the sample needs approximately 630 KB of flash and 3.3 MB
of RAM on |zephyr:board:mps2|. With the default heap, it needs approximately
400 KB of RAM. It uses no peripherals except the console.

The automatic tests use the following platforms (located
in :bridle_file:`samples/lua/tests/tests.yaml`):

.. table-from-tests-yaml::

The automatic tests compare the result of each test with the expected result, see
:file:`pytest/test_lua_tests.py`.

Building and Running
********************

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/lua/tests
     :build-dir: lua-tests-native_sim
     :board: native_sim
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Press :kbd:`CTRL+C` to stop the program.

* As emulation of |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/lua/tests
     :build-dir: lua-tests-mps2
     :board: mps2/an385
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Exit QEMU by pressing :kbd:`CTRL+A` :kbd:`x`.

Sample Output
=============

On |zephyr:board:mps2|:

.. code-block:: console

   uart:~$ lua_test run utf8
   testing UTF-8 library
   ok
   utf8: PASS, heap peak 45 KB
   uart:~$ lua_test run all
   api: SKIP, needs the test build of Lua
   attrib: FAIL, heap peak 57 KB: attrib.lua:9: module 'io' not found
   big: SKIP, leaves out all with _soft and _port
   bitwise: PASS, heap peak 46 KB
   bwcoercion: PASS, heap peak 18 KB
   calls: PASS, heap peak 787 KB
   closure: PASS, heap peak 243 KB
   code: SKIP, needs the test build of Lua
   constructs: PASS, heap peak 1178 KB
   coroutine: SKIP, needs 67000 KB, the heap has 3072 KB
   cstack: SKIP, needs 31000 KB, the heap has 3072 KB
   db: FAIL, heap peak 118 KB: db.lua:434: bad argument #1 to 'setuservalue' (userdata expected, got nil)
   errors: FAIL, heap peak 114 KB: errors.lua:30: assertion failed!
   events: PASS, heap peak 62 KB
   files: FAIL, heap peak 101 KB: files.lua:10: assertion failed!
   gc: SKIP, needs 13000 KB, the heap has 3072 KB
   gengc: PASS, heap peak 24 KB
   goto: PASS, heap peak 128 KB
   heavy: PASS, heap peak 1946 KB
   literals: PASS, heap peak 404 KB
   locals: SKIP, needs 42000 KB, the heap has 3072 KB
   main: SKIP, leaves out all with _soft and _port
   math: PASS, heap peak 182 KB
   memerr: SKIP, needs the test build of Lua
   nextvar: FAIL, heap peak 757 KB: nextvar.lua:489: attempt to index a nil value (global 'io')
   pm: PASS, heap peak 169 KB
   sort: PASS, heap peak 155 KB
   strings: FAIL, heap peak 71 KB: strings.lua:177: assertion failed!
   tpack: PASS, heap peak 92 KB
   tracegc: PASS, heap peak 14 KB
   utf8: PASS, heap peak 45 KB
   vararg: PASS, heap peak 202 KB
   verybig: PASS, heap peak 22 KB
   33 tests: 18 passed, 6 failed, 9 skipped

On |zephyr:board:native_sim|, the last line is:

.. code-block:: console

   33 tests: 22 passed, 6 failed, 5 skipped
