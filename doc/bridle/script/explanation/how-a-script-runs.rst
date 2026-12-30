.. _script_explanation_run:

How a script runs
=================

One thread, one script
**********************

The engine has one thread. It runs one script at a time. Its priority is lower than
the priority of the shell, so that the shell works while a script calculates.

Each script gets a new Lua state and an empty heap. Thus a script does not see the
variables of the script before. If the heap is full, the script fails, and the
firmware continues. The option :kconfig:option:`CONFIG_SCRIPT_LUA_HEAP_SIZE`
sets the size.

From the start to the report
****************************

#. The engine opens the libraries and adds the tables of the services.
#. It runs the lines outside of all functions. These lines define the functions
   of the script.
#. It checks the table ``params`` and puts the values of the run into it, see
   :ref:`script_howto_params`.
#. It calls ``setup()`` and then ``main()``.
#. It calls ``teardown()``. This also happens after an error and after a stop.
#. It frees the heap and sends the report to all listeners.

When the report arrives, the engine is ready for the next script. A listener can
start this script directly.

How functions run side by side
******************************

Functions in ``parallel`` and ``spawn`` do not run at the same time. One function runs
until it waits or ends, then the engine continues the next one. Thus functions can
share variables without locks. But a function that calculates for a long time delays
all others.

While all functions wait, the thread of the engine sleeps and uses no CPU time. These
events wake it:

* the end of a ``sleep`` or of a timeout
* a stop or an abort
* a service that calls :c:func:`script_state_changed`
* the regular check of the conditions, by default each 100 ms

The engine then calls all conditions again. It also does this after each function that
continued, because the function can change a variable. A change that a condition makes
does not count. If a condition is true only for a short time, the engine can miss it.

Each function that waits lets all others run once, also if there is nothing to wait
for.

.. _script_end_time:

Why a script cannot prevent its end
***********************************

A script can catch errors with ``pcall``. If the engine raised only one error, a
loop around ``pcall`` could continue forever. Thus the engine uses other means:

* Lua calls the engine after each 100 instructions. If the script must end, the
  engine raises an error with each instruction and refuses new memory. A script can
  catch such an error, but its next instruction raises the next one.
* Library functions that can take long ask the engine too. Examples are
  ``string.find``, ``table.move`` and ``collectgarbage``. The comparison of two
  texts does the same.
* Lua does not call the engine during a finalizer (``__gc``). Thus scripts cannot
  have finalizers.

Some steps have no interruption. Thus there is no fixed maximum for the time until a
script ends. These are the worst cases that we found, on an emulated Cortex-M3 with
31 million instructions per second:

.. list-table::
   :header-rows: 1

   * - Step
     - Heap of 32 KB
     - Heap of 128 KB
   * - One run of the garbage collector, for a table with many linked weak keys
     - 0.06 s
     - 1.18 s
   * - 100 instructions that read a table, with a very long text as the key
     - 0.14 s
     - 0.46 s

The first row is a complete collection of a full heap. It is possible in the modes
automatic and while waiting. If the garbage collection is off, a similar script ended after
0.01 s with 32 KB, and after 0.05 s with 128 KB. The engine needs this time to free all
objects.

The time of the garbage collector can grow with the square of the heap size. Choose a
small heap if a script must end fast.

A text that does not fit into the heap starts up to two of these runs. With many weak
keys, this took 26 ms with 32 KB and 1.73 s with 128 KB. With an empty heap, it took
1.2 ms.

One limit stays: the engine cannot interrupt a C function of a service.

A variable with the attribute ``close`` does not run its ``__close`` function after
an uncaught error or a stop. Use ``teardown()`` to clean up.

How the engine knows the line
*****************************

When a function waits, the engine stores its line. While a function calculates, the
engine reads the line after each 1000 instructions. The option
:kconfig:option:`CONFIG_SCRIPT_STATUS_INTERVAL` changes this number. If a C function
of a service blocks, the status shows the line that the engine read last.

The status is a copy. Thus another thread can read it at any time, and it does not
touch the memory of the script.

For the trace, Lua calls the engine at each line. The console is usually slower than
a script. The engine then waits for the console and does not leave out lines. After
each line, it checks if the script must end.

These are the costs, on an emulated Cortex-M3 with 31 million instructions per second.
The loop runs 300000 lines:

.. list-table::
   :header-rows: 1

   * - Options
     - Flash
     - RAM
     - Time of the loop
   * - Both off
     - 0
     - 0
     - 0.63 s
   * - Status
     - 0.5 KB
     - 0.1 KB
     - 0.63 s
   * - Status and trace, trace switched off
     - 0.7 KB
     - 0.1 KB
     - 0.63 s
   * - Status and trace, trace switched on
     - 0.7 KB
     - 0.1 KB
     - 9.9 s, without the time of a console

The shell commands need 0.7 KB of flash more. With the status, each wait also costs
some time: 2000 calls of ``parallel()`` need 0.58 s instead of 0.50 s.

How the prompt works
********************

The prompt is a script that waits for input. It keeps the same Lua state for all inputs.
Each input runs in the same way as ``main()``, so it can wait and use ``parallel``.

:kbd:`Ctrl+C` uses the same means as a stop, but only for the current input. ``script
stop`` from another shell ends the prompt and calls ``teardown()``, if this function
exists. :kbd:`Ctrl+D` does not call it.

While an input runs, 4 KB of the heap stay free. The engine needs them to load the next
input.

Why the stack is safe
*********************

Nested calls in a script need stack in the thread of the engine. Lua compares the
free stack with a reserve at each nested call. If too little stack is free, the
script fails with the message ``C stack overflow``.
:kconfig:option:`CONFIG_LUA_STACK_CHECK` describes this check.

How services register
*********************

A service registers its functions in a file of its own. The linker collects these
tables, and the engine adds them to each new Lua state. Thus neither the engine nor
``main.c`` changes for a new service.
