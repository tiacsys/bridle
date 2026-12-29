.. _script_howto_lua_library:

Use Lua as a library
====================

This guide adds Lua to a Zephyr application, for example ``hello_world``. The
code comes from the sample :ref:`lua-hello-sample`. The application uses the C
API of Lua. The `Lua manual`_ describes each of its functions.

Get the sources
***************

Fetch the Lua sources into your workspace:

.. code-block:: console

   $ west update lua

Enable Lua
**********

#. Add these lines to :file:`prj.conf`:

   .. literalinclude:: ../../../../samples/lua/hello/prj.conf
      :language: cfg
      :start-at: CONFIG_HW_STACK_PROTECTION
      :end-at: CONFIG_SYS_HEAP_RUNTIME_STATS

   The default stack of ``main()`` is too small for Lua. With the stack
   protection, a stack overflow stops the firmware with a clear message. On
   |zephyr:board:native_sim|, the build gives a warning, because this board has no
   stack protection.

#. Include these headers in :file:`src/main.c`:

   .. literalinclude:: ../../../../samples/lua/hello/src/main.c
      :language: c
      :start-at: #include <zephyr/kernel.h>
      :end-at: #include <lualib.h>

Do not add the directory of the Lua sources to the include path. Its headers do
not know your Kconfig options. The linker then reports an error, for example
``undefined reference to `lua_newstate'``.

Add a script
************

#. Write the script :file:`src/hello.lua`:

   .. literalinclude:: ../../../../samples/lua/hello/src/hello.lua
      :language: lua
      :start-at: print(

#. Put the script into the firmware. Add these lines to the end of
   :file:`CMakeLists.txt`:

   .. literalinclude:: ../../../../samples/lua/hello/CMakeLists.txt
      :language: cmake
      :start-at: generate_inc_file_for_target

#. Include the generated file as an array:

   .. literalinclude:: ../../../../samples/lua/hello/src/main.c
      :language: c
      :start-at: static const char hello_lua
      :end-at: };

Give Lua its memory
*******************

Lua gets all its memory from one function of the application. This includes the
memory for the parser. Write this function. Here it uses a heap of its own:

.. literalinclude:: ../../../../samples/lua/hello/src/main.c
   :language: c
   :start-at: /* All memory of Lua
   :end-before: /* A C function

If the heap is full, the script ends with the error ``not enough memory``. The
firmware continues to run.

For a heap of more than 256 KB on a 32-bit target, set
``CONFIG_SYS_HEAP_AUTO=y``. Zephyr can select ``CONFIG_SYS_HEAP_SMALL_ONLY``,
for example on |zephyr:board:native_sim|, and such a heap is then corrupted.

Run the script
**************

#. Write a C function for the script:

   .. literalinclude:: ../../../../samples/lua/hello/src/main.c
      :language: c
      :start-at: /* A C function
      :end-before: /* Lua calls this

#. Open the libraries, load the script, and call its function:

   .. literalinclude:: ../../../../samples/lua/hello/src/main.c
      :language: c
      :start-at: /* Lua calls this
      :end-before: /* Needs CONFIG

#. Make a Lua state and call ``run_script()`` in protected mode. Then an error in
   the script does not stop the firmware:

   .. literalinclude:: ../../../../samples/lua/hello/src/main.c
      :language: c
      :start-at: /* Needs CONFIG

#. Build and run the application. The sample :ref:`lua-hello-sample` shows the
   output.

Select the libraries
********************

``luaL_openlibs()`` opens all libraries that are enabled in Kconfig. The base
library is always available.

.. list-table::
   :header-rows: 1

   * - Library
     - Option
     - Default
   * - ``string``
     - :kconfig:option:`CONFIG_LUA_LIB_STRING`
     - on
   * - ``table``
     - :kconfig:option:`CONFIG_LUA_LIB_TABLE`
     - on
   * - ``math``
     - :kconfig:option:`CONFIG_LUA_LIB_MATH`
     - on
   * - ``utf8``
     - :kconfig:option:`CONFIG_LUA_LIB_UTF8`
     - off
   * - ``coroutine``
     - :kconfig:option:`CONFIG_LUA_LIB_COROUTINE`
     - off
   * - ``debug``
     - :kconfig:option:`CONFIG_LUA_LIB_DEBUG`
     - off

To open only some of the enabled libraries in a state, name them:

.. code-block:: c

   luaL_openselectedlibs(L, LUA_GLIBK | LUA_STRLIBK, 0);

Lua ignores a library in this list that is not enabled.

Select the width of the numbers
*******************************

By default, integers and floats have 32 bits. To use 64 bits, enable
:kconfig:option:`CONFIG_LUA_INTEGER_64BIT`,
:kconfig:option:`CONFIG_LUA_FLOAT_64BIT`, or both.

Save flash and RAM
******************

* If all scripts are bytecode, disable :kconfig:option:`CONFIG_LUA_PARSER`. The
  sample is then 20 KB smaller on |zephyr:board:mps2|. The bytecode must come
  from the same version of Lua, with the same widths of the numbers. A build with
  the script engine makes a compiler for the PC, see
  :ref:`script_howto_compiled`. Without the engine, make the bytecode with
  ``string.dump`` on a device that has the parser.
* Disable the libraries that your scripts do not use.
* Decrease :kconfig:option:`CONFIG_LUA_BUFFER_SIZE`. Lua puts buffers of this
  size on the stack of the thread.

Make sure that the stack is large enough
****************************************

Nested calls and nested syntax use the stack of the thread. The sample uses
2.6 KB on |zephyr:board:mps2|. The option
:kconfig:option:`CONFIG_LUA_MAX_C_CALLS` limits the depth. A script that exceeds
the limit ends with an error. This table shows the highest stack use of such
scripts on |zephyr:board:mps2|:

.. list-table::
   :header-rows: 1

   * - Script with endless nesting
     - 200 levels (default)
     - 30 levels
   * - parentheses
     - 24 KB
     - 5 KB
   * - functions in functions
     - 34 KB
     - 7 KB
   * - ``pcall`` that calls itself
     - 98 KB
     - 15 KB
   * - ``load`` that calls itself
     - 144 KB
     - 22 KB
   * - ``string.gsub`` that calls itself
     - 171 KB
     - 26 KB
   * - ``string.gsub`` with a table that calls it again through ``__index``
     - 176 KB
     - 27 KB

If you know all scripts, measure their stack use and add a reserve. If you do not
know them, enable :kconfig:option:`CONFIG_LUA_STACK_CHECK`. Lua then looks at the
free space on the stack at each nested call. If less space is free than
:kconfig:option:`CONFIG_LUA_STACK_RESERVE`, the script ends with an error. Thus
a script cannot cause a stack overflow, also with a stack of 6 KB. If one of your
own C functions needs more stack than the reserve, increase the reserve. A build
with :kconfig:option:`CONFIG_NO_OPTIMIZATIONS` needs a stack of 12 KB.

|zephyr:board:native_sim| does not have this option. It uses the large stacks of
the PC. For other boards without the option, do both steps:

#. Decrease :kconfig:option:`CONFIG_LUA_MAX_C_CALLS`. Use 30 levels or
   more for ordinary scripts. With 20 levels, a pattern with seven captures
   already fails.
#. Give the thread a stack of 1 KB for each level, plus the stack that your own C
   functions need.

Smaller buffers help only a little. With 64 bytes for
:kconfig:option:`CONFIG_LUA_BUFFER_SIZE` and 8 for
:kconfig:option:`CONFIG_LUA_MAX_CAPTURES`, the worst case decreases from 0.9 KB
to 0.7 KB for each level.

End a script that runs too long
*******************************

The function ``lua_sethook()`` can end a script after a number of instructions.
The hook does not run during a C function. A bad pattern keeps ``string.find``
busy for hours, and ``table.move`` can do the same.

To end these functions too, enable :kconfig:option:`CONFIG_LUA_INTERRUPT` and
write this function:

.. code-block:: c

   #include <lua_limits.h>

   bool lua_interrupted(void)
   {
           return atomic_get(&stop_request) != 0;
   }

If it returns ``true``, the library function raises an error. Lua calls it often,
so keep it short. After the first ``true``, return ``true`` until the end of the
script.

This does not end each script. A script can catch the errors with ``pcall``, and no
hook runs during a finalizer (``__gc``). If you do not know the scripts, use the
script engine. It handles these cases, see :ref:`script_explanation_run`.

.. _`Lua manual`: https://www.lua.org/manual/5.5/manual.html#4
