.. _script_howto_lua_tests:

Run Lua's own tests
===================

This guide runs the tests of the Lua project on your board, with the sample
:ref:`lua-tests-sample`. Use it to examine the Lua library on a new board or
after a change of its configuration.

Get the sources
***************

Fetch the Lua sources into your workspace. They contain the tests:

.. code-block:: console

   $ west update lua

The sources come from the repository `tiacsys/lua`_. The tests are a part of Lua,
Copyright (C) 1994-2026 Lua.org, PUC-Rio, and have the MIT license. The firmware
of the sample contains them, see :ref:`lua-tests-sample`.

.. _`tiacsys/lua`: https://github.com/tiacsys/lua

Run the tests
*************

#. Build and run the sample, here on |zephyr:board:mps2|:

   .. zephyr-app-commands::
      :app: bridle/samples/lua/tests
      :build-dir: lua-tests-mps2
      :board: mps2/an385
      :west-args: -p
      :goals: run
      :host-os: unix

#. Run all tests:

   .. code-block:: console

      uart:~$ lua_test run all

   The last line counts the results:

   .. code-block:: console

      33 tests: 18 passed, 6 failed, 9 skipped

#. Run one test to see its output:

   .. code-block:: console

      uart:~$ lua_test run strings

   .. code-block:: console

      testing strings and string library
      strings: FAIL, heap peak 71 KB: strings.lua:177: assertion failed!

#. Compare each ``FAIL`` with the reasons in :ref:`lua-tests-sample`. A test that
   is not in this list points to a fault.

Use another board
*****************

#. Add the file :file:`boards/<board>.conf` to the sample. Set the size of the
   heap in bytes, for example 1 MB:

   .. code-block:: cfg

      CONFIG_SAMPLE_LUA_TESTS_HEAP_SIZE=1048576

#. If ``CONFIG_SYS_HEAP_SMALL_ONLY`` is set, also add
   ``CONFIG_SYS_HEAP_AUTO=y``. The build stops with a message if this option is
   missing.

#. Build and run the sample. It skips the tests that need more memory.
