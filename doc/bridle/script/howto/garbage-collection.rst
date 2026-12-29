.. _script_howto_garbage_collection:

Choose when the garbage collection runs
=======================================

A script creates objects, for example tables and texts. The garbage collector frees the
objects that the script no longer uses. The script pauses during this time. If a pause
disturbs your measurement, choose another mode.

Choose a mode
*************

#. Look at the pauses of your script:

   .. code-block:: console

      uart:~$ script status
      script hang: main
        line 8: calculates
      garbage collection: 1 complete, longest pause 362 us
      memory: 14560 of 32768 bytes used, highest use 14560 bytes

#. Select one of these options:

   .. list-table::
      :header-rows: 1
      :widths: 38 62

      * - Option
        - Use it if
      * - :kconfig:option:`CONFIG_SCRIPT_LUA_GC_AUTOMATIC` (default)
        - short pauses at any time do no harm.
      * - :kconfig:option:`CONFIG_SCRIPT_LUA_GC_WAITING`
        - the script waits regularly, for example with ``sleep``, and must not pause
          between the waits.
      * - :kconfig:option:`CONFIG_SCRIPT_LUA_GC_OFF`
        - the script is short, or it creates few objects.

#. Run the script again and compare the status.

While waiting
*************

The engine collects in small steps while all functions of the script wait. It expects that
a step takes as long as the longest one before, and starts it only if the rest of the wait
is longer. After waits that are too short, it expects less and tries again. Then a step can
end too late. In one measurement, this delayed the script by 0.6 ms.

* Waits of 2 ms were sufficient in our measurement. Waits of 1 ms were too short. The
  engine counts complete ticks, thus a wait must also be longer than two ticks, see
  ``CONFIG_SYS_CLOCK_TICKS_PER_SEC``.
* If the waits are too short, the heap becomes full. Then the script pauses for a complete
  collection. Look at the status: this pause can be much longer than in the automatic mode.
* Some steps have no limit: a large table, or many linked weak keys. Such a step can delay
  the script in each collection. The status shows the longest delay. Then use the automatic
  mode.
* Leave some KB of the heap free. If the script keeps the heap nearly full, complete
  collections happen often, also between the waits.

Off
***

Nothing frees memory until the script ends. If the heap is full, the script fails with
``not enough memory``. The next script starts with an empty heap.

* ``teardown()`` has 4 KB of its own and can use about 3 KB of it. If it needs more,
  increase :kconfig:option:`CONFIG_SCRIPT_LUA_TEARDOWN_HEAP_SIZE`.
* ``collectgarbage`` raises an error. Only ``"count"`` and ``"isrunning"`` work.
* In the prompt, the engine still collects between two inputs. Thus ``t = nil`` frees
  memory there.

Compare the pauses
******************

We measured this on an emulated Cortex-M3 with 31 million instructions per second. The
script creates 3000 tables with a name and three values, or texts of 300 characters. Your
CPU gives other values. With 32 KB, the automatic mode sometimes needs a complete
collection, thus its pause depends on the script.

.. list-table::
   :header-rows: 1

   * - Script
     - Heap
     - Automatic
     - While waiting
     - Off
   * - does not wait
     - 32 KB
     - 3 to 8 ms
     - 8.6 ms
     - fails after 35 ms
   * - does not wait
     - 128 KB
     - 3.3 ms
     - 49 ms
     - fails after 163 ms
   * - waits 1 ms after 10 tables
     - 32 KB
     - 3 to 8 ms
     - 8.9 ms
     - fails after 46 ms
   * - waits 2 ms after 10 tables
     - 32 KB
     - 3 to 8 ms
     - no pause
     - fails after 51 ms
   * - waits 2 ms after 10 tables
     - 128 KB
     - 3.4 ms
     - no pause
     - fails after 270 ms
   * - creates 2000 texts, does not wait
     - 32 KB
     - 3 to 8 ms
     - 3.4 ms
     - fails after 30 ms
   * - creates 2000 texts, waits 2 ms after 5 texts
     - 32 KB
     - 3 to 8 ms
     - no pause
     - fails after 51 ms
   * - compiled, does not wait
     - 32 KB
     - 3 to 8 ms
     - 8.9 ms
     - fails after 36 ms

Compiled scripts create the same garbage while they run. They only need less memory to
load.

Free memory for a large table
*****************************

If the heap is nearly full, a script can fail with ``not enough memory`` while a table
grows, although a complete collection would free enough memory. This happens mostly after
the script created texts that are longer than :kconfig:option:`CONFIG_LUA_BUFFER_SIZE`, for
example with ``string.format``. When the heap is full, Lua collects, but it does not free
the memory that such a text needed during its creation. With very little free memory, it
also happens without long texts.

The safe solution is a larger heap. If this is not possible, collect twice directly before
the script fills the table. Then the failure is much less likely, but still possible:

.. code-block:: lua

   collectgarbage()
   collectgarbage()
   local t = {}
   for i = 1, 200 do t[i] = i end

We measured this on an emulated Cortex-M3 with a heap of 32 KB, long texts, and 230 other
tables with two values each. Without the two calls, 46 of 100 tries failed, and with them 3.

If the garbage collection is off, ``collectgarbage`` does not help. Use a larger heap.

Choose the size of the heap
***************************

Start with the default of 32 KB, and increase it only if the script needs more memory. A
large heap makes a complete collection longer, and thus also the time until a stopped
script ends, see :ref:`script_end_time`. In the mode off, the heap must hold all objects
of the complete run.

Each function that runs side by side and creates a long text needs about 160 bytes more.
