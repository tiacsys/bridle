.. _script_howto_compiled:

Build a firmware without the Lua parser
=======================================

Without the parser of Lua, the firmware is smaller. It runs only scripts that
were compiled on the PC.

Build the firmware
******************

Set :kconfig:option:`CONFIG_LUA_PARSER` to ``n``:

.. code-block:: console

   west build -p -b mps2/an385 bridle/samples/script/tour -- -DCONFIG_LUA_PARSER=n

The build compiles the scripts of ``bridle_script()``. An error in a script
now stops the build:

.. code-block:: console

   bad:1: unexpected symbol near '='

The build also makes the compiler :file:`bridle-luac` for the PC. It needs only
the C compiler of the PC and the sources of Lua in your workspace. It was tested
on Linux. It should work on macOS, but nobody tried. It does not work on Windows.

A board with big-endian byte order cannot run compiled scripts, so the build
stops there without the parser.

The sample :ref:`script-tour-sample` on |zephyr:board:mps2| needs:

.. list-table::
   :header-rows: 1
   :widths: 40 30 30

   * -
     - With parser
     - Without parser
   * - Flash
     - 167,012 bytes
     - 148,444 bytes
   * - Static RAM
     - 53,288 bytes
     - 53,288 bytes
   * - Heap of the script ``hello``
     - 12,356 bytes
     - 12,180 bytes
   * - Heap of the script ``parallel``
     - 16,924 bytes
     - 15,140 bytes

Compile a script and send it
****************************

#. Compile the script with the compiler of the build of your firmware:

   .. code-block:: console

      build/bridle-luac/bridle-luac blink.lua blink.luac

#. Send the compiled script as :ref:`script_howto_send` shows. The name on the
   device ends with ``.lua``, also for a compiled script:

   .. code-block:: console

      smpmgr --port /dev/ttyACM0 file upload blink.luac /lfs/scripts/blink.lua

Use the same name for the script on the PC and on the device. The compiled
script contains the name, and error messages show it.

Damaged files
*************

Lua does not check compiled code, and damaged code can stop the firmware. So a
compiled script starts with a header with the version of Lua, the settings of
Lua that change the code, the length and a checksum. The engine refuses a damaged
file, and a file with another header:

.. code-block:: console

   blink: the compiled script is damaged

A compiler of another build can make a file that the device refuses. Compile
again after a change of Lua or of its settings. The header names the release of
Lua, not the exact sources. So the engine does not notice two different states of
the sources of the same release: compile again after each update of Lua.

.. warning::

   The checksum is no protection against an attack. Somebody who can send
   scripts can make a file that stops the firmware. A signature protects
   against this, and the engine has none.

Line numbers
************

A compiled script keeps the names and line numbers for error messages. With
:kconfig:option:`CONFIG_SCRIPT_LUA_BYTECODE_STRIP`, the build removes them from
the scripts of the firmware, and :command:`bridle-luac -s` removes them from a
file. The scripts are then smaller. An error message then has the name of the
script, but no line and no names of variables:

.. code-block:: console

   heat: attempt to index a nil value

Lua copies such a script into its heap, so it needs more memory than a script
with line numbers that stays in flash.

Status, trace and prompt
************************

``script status`` and ``script trace`` work with compiled scripts that have line
numbers. Without line numbers, the status shows ``line ?``, and the trace shows
nothing:

.. code-block:: console

   uart:~$ script status
   script heat: main
     line ?: waits in sleep

The prompt needs the parser, so a firmware without it has no
:kconfig:option:`CONFIG_SCRIPT_REPL`.

A firmware with the parser
**************************

With the parser, the engine takes text. It runs compiled scripts only with
:kconfig:option:`CONFIG_SCRIPT_LUA_BYTECODE`.

Lua uses the code of a compiled script where it is, for example in flash. So
the script needs less memory. The engine does this if the script starts at an
address that is a multiple of 4.
