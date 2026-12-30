.. _script_reference_c_api:

C API
=====

Enable the engine with :kconfig:option:`CONFIG_SCRIPT`.

Scripts in the firmware
***********************

.. code-block:: cmake

   bridle_script(<file> [<file> ...])

This CMake function puts Lua files into the firmware and registers them. Without
the parser of Lua, the build compiles them first, see
:ref:`script_howto_compiled`. The name
of a script is the name of its file without the extension. Each name must be unique.
If :kconfig:option:`CONFIG_SCRIPT` is disabled, the function does nothing.

A script can start with a line for a PC, for example ``#!/usr/bin/lua``. The engine
ignores this line.

.. code-block:: cmake

   bridle_script_compile(<file> <output>)

This CMake function compiles a script, but does not register it. It needs
:kconfig:option:`CONFIG_SCRIPT_LUA_BYTECODE`.

Engine
******

.. code-block:: c

   #include <bridle/script/script.h>

.. doxygengroup:: script
   :project: bridle

* :c:macro:`SCRIPT_DEFINE` registers a script.
* :c:func:`script_find` finds a registered script.
* :c:func:`script_start`, :c:func:`script_stop` and :c:func:`script_abort` start
  and end a script.
* :c:func:`script_start_params` starts a script with values for its parameters,
  see :ref:`script_howto_params`.
* :c:func:`script_stop_run` and :c:func:`script_abort_run` end one run, and never the next
  script.
* :c:func:`script_state_changed` tells the engine that a service has a new state.
* :c:func:`script_running` returns the running script.
* :c:func:`script_heap_get` returns the memory use.
* :c:func:`script_status_get` returns the phase and the current lines.
* :c:func:`script_trace_set` switches the trace of the lines.
* :c:func:`script_repl_start` starts the prompt, and :c:func:`script_repl_input` gives it
  the bytes from a console.
* :c:macro:`SCRIPT_LISTENER_DEFINE` registers functions for the output and for
  the report :c:struct:`script_report`. The report also says if the run was a prompt.
* :c:macro:`SCRIPT_LISTENER_RUN_DEFINE` registers functions for the start and
  the end of each run.
* :c:macro:`SCRIPT_LISTENER_PRINT_DEFINE` registers functions for the start, each
  ``print`` and the end of a run. Use it if you need the time of a ``print``.
* :c:macro:`SCRIPT_LISTENER_PARAMS_DEFINE` registers a function for the values of
  the parameters of each run.

Scripts in files
****************

The option :kconfig:option:`CONFIG_SCRIPT_FS` adds the files of the folder
:kconfig:option:`CONFIG_SCRIPT_FS_PATH`. The application mounts the file
system.

.. code-block:: c

   #include <bridle/script/fs.h>

.. doxygengroup:: script_fs
   :project: bridle

If littlefs cannot mount a damaged file system, it formats it at the next
mount. All scripts in files are then gone. The scripts of the firmware still
start.

* :c:func:`script_fs_start` reads a file and starts the script, and
  :c:func:`script_fs_start_params` does this with values for its parameters.
* :c:func:`script_fs_install` makes a complete file a script.
* :c:func:`script_fs_remove` removes the file of a script.
* :c:func:`script_fs_exists` and :c:func:`script_fs_foreach` find the files.

The option :kconfig:option:`CONFIG_SCRIPT_MCUMGR` receives scripts with MCUmgr,
see :ref:`script_howto_send`.

Record of runs
**************

The option :kconfig:option:`CONFIG_SCRIPT_LOG` keeps a record of each run, see
:ref:`script_howto_log`.

.. code-block:: c

   #include <bridle/script/log.h>

.. doxygengroup:: script_log
   :project: bridle

* :c:func:`script_log_last` returns the number of the last run.
* :c:func:`script_log_read` reads the record of a run.
* :c:func:`script_log_lost` counts the records that the engine could not write.

Functions of a service
**********************

.. code-block:: c

   #include <bridle/script/lua.h>

.. doxygengroup:: script_lua
   :project: bridle

* :c:macro:`SCRIPT_LUA_LIB_DEFINE` registers a table of functions.
* :c:macro:`SCRIPT_LUA_LIB_CONSTS_DEFINE` also adds constants to the table.
