.. _script_howto_prompt:

Try Lua on the device
=====================

Type Lua at a prompt and see the result at once. Use the prompt only during
development: everyone at the console can control all outputs.

Open the prompt
***************

#. Enable :kconfig:option:`CONFIG_SCRIPT_REPL`, and build again. The prompt
   needs the parser of Lua (:kconfig:option:`CONFIG_LUA_PARSER`). The sample
   :ref:`script-tour-sample` already does this.

#. Enter ``script repl``:

   .. code-block:: console

      uart:~$ script repl
      lua> 6 * 7
      42
      lua> x = 5
      lua> function add(a)
      ...>     return a + x
      ...> end
      lua> add(1)
      6

   If an input is not complete, the prompt changes to ``...>``.

#. Press :kbd:`Ctrl+D` on an empty line to leave.

The prompt counts as the one script that runs. Other scripts can start after you leave
it.

.. warning::

   Outputs keep their state after :kbd:`Ctrl+C` and :kbd:`Ctrl+D`. A pump that you
   started continues to run. Switch it off yourself.

Try the functions of a script
*****************************

``script repl <name>`` loads a script, but does not call its functions. Then you call them
one at a time:

.. code-block:: console

   uart:~$ script repl teardown
   lua> setup()
   lua> heater.get()
   20
   lua> main()
   power	20
   teardown:10: the test failed
   lua> teardown()
   power	0

The lines outside of functions run at once when the script loads, also in a script with
a ``main()``. Before you load a script, make sure that these lines switch nothing on.

The script needs a function ``main()``. If it has none, you get an error. Do not rely on
this check: some scripts run their lines before the error comes.

End an input
************

:kbd:`Ctrl+C` ends an endless loop or a long wait. The variables stay:

.. code-block:: console

   lua> while true do end
   ^C
   lua> x
   5

If an input fills the heap, the next one can free the memory:

.. code-block:: console

   lua> t = {} while true do t[#t + 1] = {} end
   not enough memory
   lua> t = nil

Paste a script
**************

If Lua cannot load an input, the prompt ignores everything until you press
:kbd:`Ctrl+C`:

.. code-block:: console

   lua> function warm()
   ...>     if heater.get() = 0 then
   input:2: 'then' expected near '='
   the prompt ignores all input until you press Ctrl+C
   ^C
   lua>

Without this rule, the next lines of the function would run alone, for example a line
that switches the heater on. The speed of the paste does not matter.

* Press :kbd:`Ctrl+C` only after the paste ended. The prompt then drops input until no
  byte comes for 50 ms. Later lines run.

.. warning::

   After an error at run time, a line from inside a function can run alone, for example a
   line that switches an output on. Lua can load ``functoin (a)``, because this is a call.
   It fails only when it runs. The prompt then drops only what follows within 50 ms. If
   the paste has a delay for each line, the next lines run.

Know the limits
***************

* ``local`` variables end with their input. Use global variables.
* Functions of ``spawn`` also end with their input.
* The keys :kbd:`Backspace` and :kbd:`Ctrl+U` delete, and the cursor keys up and down
  select an old line. The cursor keys left and right have no effect.
* If the message ``the input is too fast`` or ``the input is too long`` comes, nothing
  of this input runs, and you must press :kbd:`Ctrl+C`.
  :kconfig:option:`CONFIG_SCRIPT_REPL_QUEUE_SIZE` and
  :kconfig:option:`CONFIG_SCRIPT_REPL_INPUT_SIZE` set the sizes.
* A very fast paste can lose bytes before they reach the prompt. If this happens, set a
  delay for each line in the terminal program, or increase
  :kconfig:option:`CONFIG_SHELL_BACKEND_SERIAL_RX_RING_BUFFER_SIZE`.
* Another thread can print while you type. Your line stays valid, also if it is no longer
  complete on the screen.
