.. _script_howto_wait:

Wait, and do things side by side
================================

The scripts of this guide are in the sample :ref:`script-tour-sample`.

Wait for a service
******************

A command such as ``pump.move(5)`` starts something and returns at once.

* To wait for the result, give ``wait_until`` a function that returns the state. Write
  it without parentheses:

  .. code-block:: lua

     pump.move(5)
     wait_until(pump.finished)

* To limit the time, add a timeout in seconds. After this time, ``wait_until`` raises
  an error:

  .. code-block:: lua

     wait_until(pump.finished, {timeout = 1})

* To wait for more than one service, write a function:

  .. code-block:: lua

     wait_until(function()
         return pump.finished() and heater.get() == 0
     end)

  All parts must be true at the same moment. The engine does not remember that one
  part was true before. If a service reports a change while the function runs, the
  engine calls the function again. Thus this rule needs services that report their
  changes. If the changes never stop, the engine accepts the tenth true result. Thus
  a service with very frequent reports makes each true condition run up to 10 times.

  Other functions run before the first check. A condition that is true at the call can
  be false after that. Then ``wait_until`` waits, or the timeout ends it.

  The function must only read the state. It must not change a variable.

* To wait for a fixed time, use ``sleep(0.5)``.

Give an action a fixed time
***************************

``sleep`` counts from its call. To count from an earlier point, start a timer there,
and call ``join()`` where the script must wait for the rest of the time:

.. literalinclude:: ../../../../samples/script/tour/scripts/timer.lua
   :language: lua
   :start-at: local function dispense
   :end-before: function teardown

The second call of ``dispense`` needs more than its time. Then ``join()`` prints a
warning and returns how late the script was. A strict script stops at this point:

.. code-block:: lua

   assert(t:join() == 0, "too late")

``finished()`` tells if the time is over. A ``wait_until`` with this function is
slower to continue than ``join()``. For all rules, see
:ref:`script_lua_functions_timers`.

Do things side by side
**********************

Give ``parallel`` a function for each thing. The script continues when all of them
end:

.. literalinclude:: ../../../../samples/script/tour/scripts/parallel.lua
   :language: lua
   :start-at: local function dispense
   :end-before: function teardown

If one function has an error, the engine ends the others, and ``parallel`` raises the
error.

Use ``parallel`` also if each condition must become true once, but not all at the same
moment. Then each function waits for one condition.

Do something in the background
******************************

``spawn`` starts a function and continues. The handle ends the function or waits for
it:

.. literalinclude:: ../../../../samples/script/tour/scripts/background.lua
   :language: lua
   :start-at: local function pulse
   :end-before: function teardown

The function starts when the current function waits. If ``main()`` ends without a
wait, the background function never runs.

An error in a background function ends the script, if the function does not catch it
with ``pcall``.
