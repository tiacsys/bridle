.. _script_tutorial_own_binding:

Your own binding
================

A binding is the code that gives the functions of a service to one user, for example
to scripts. In this tutorial, you copy the sample :ref:`script-led-sample` and add a
function of your own to its service and to its
binding. You need no hardware. The emulator QEMU runs
the firmware.

Before you start, do the tutorial :ref:`script_tutorial_first_script`.

Copy the sample
***************

#. Fetch the Lua sources:

   .. code-block:: console

      $ west update lua

#. Copy the sample to a new folder in your workspace:

   .. code-block:: console

      $ cp -r bridle/samples/script/led my-led

#. Build and run your copy:

   .. zephyr-app-commands::
      :app: my-led
      :build-dir: my-led
      :board: mps2/an385
      :west-args: -p
      :goals: run
      :host-os: unix

   If CMake does not find Bridle, run :ref:`west bridle-export <west-bridle-export>`
   once.

#. Start the script:

   .. code-block:: console

      uart:~$ script start blink
      [blink] blinked 5 times
      script blink: done after 2150 ms, highest memory use 14796 bytes

#. Press :kbd:`CTRL+A` :kbd:`x` to exit QEMU.

Look at the binding
*******************

The service in :file:`src/led.c` knows nothing about Lua. All that scripts can do
with it is in :file:`src/led_lua.c`, which has three parts. Around them are only the
includes and the helpers ``check_end`` and ``report``.

A C function for each Lua function:

.. literalinclude:: ../../../../samples/script/led/src/led_lua.c
   :language: c
   :start-at: static int l_on
   :end-before: static int l_off

The list of the functions, and the name of their table:

.. literalinclude:: ../../../../samples/script/led/src/led_lua.c
   :language: c
   :start-at: static const luaL_Reg
   :end-at: SCRIPT_LUA_LIB_DEFINE

A function that tells the engine about each change of the state. A script that waits
for the LED then continues at once:

.. literalinclude:: ../../../../samples/script/led/src/led_lua.c
   :language: c
   :start-at: /* A script that waits

Add a function
**************

The new function ``led.toggle()`` switches the LED over. It reads the state and
changes it. The shell can send a command between these two steps, so the service
does both under its lock.

#. Add this function to :file:`my-led/src/led.c`, before ``led_blink()``:

   .. code-block:: c

	int led_toggle(void)
	{
		int ret;

		k_mutex_lock(&lock, K_FOREVER);
		half_periods = 0;
		ret = switch_pin(!lit);
		k_mutex_unlock(&lock);
		notify();

		return ret;
	}

#. Declare it in :file:`my-led/src/led.h`:

   .. code-block:: c

	int led_toggle(void);

#. Add this function to :file:`my-led/src/led_lua.c`, before ``led_funcs``:

   .. code-block:: c

	static int l_toggle(lua_State *L)
	{
		check_end(L, 0);

		return report(L, led_toggle());
	}

   ``check_end`` rejects arguments. ``report`` makes a Lua error from an error code
   of the service.

#. Add the function to the list ``led_funcs``:

   .. code-block:: c

		{"toggle", l_toggle},

#. Replace the content of :file:`my-led/scripts/blink.lua`:

   .. code-block:: lua

      function main()
          led.toggle()
          print("on", led.is_on())
          sleep(0.5)
          led.toggle()
          print("on", led.is_on())
      end

#. Build, run, and start the script:

   .. code-block:: console

      uart:~$ script start blink
      [blink] on	true
      [blink] on	false
      script blink: done after 570 ms, highest memory use 14320 bytes

To call ``led.toggle()`` by hand at a :ref:`prompt <script_howto_prompt>`, add
``-- -DCONFIG_SCRIPT_REPL=y`` to the build command.

Check a wrong call
******************

#. In the script, replace the first ``led.toggle()`` with ``led.toggle(1)``.

#. Build, run, and start the script:

   .. code-block:: console

      uart:~$ script start blink
      blink:2: bad argument #1 to 'toggle' (too many arguments)
      script blink: failed after 50 ms, highest memory use 14424 bytes

   The message contains the name of the script and the line. For a function with
   arguments, see how ``l_blink`` checks the type and the range of each argument.

Leave out the binding
*********************

#. Build and run your copy without the binding:

   .. code-block:: console

      $ west build -d build/my-led -t run -- -DCONFIG_APP_LED_LUA=n

#. List the scripts and switch the LED from the shell:

   .. code-block:: console

      uart:~$ script list
      memory: 0 of 32768 bytes used, highest use 0 bytes
      uart:~$ led on
      uart:~$ led status
      on

   The script is gone, because it needs the binding. The service and its shell
   command work without a change.

You added a function to a service and to its binding. The engine stayed as it was.

Use your own service
********************

Your service needs these parts for the script binding:

* Commands that change the state before they return, and return an error code.
* One function that returns the state and the fault together, as ``led_get_state()``
  does. Two calls can give parts that do not fit together.
* A listener that the service calls after each change, also after a fault.

The binding follows these rules:

* A command clears an old fault. It raises an error only if it fails itself.
* Each function that returns a part of the state raises an error after a fault, also
  one that returns a number.

In your copy, replace :file:`src/led.c` and :file:`src/led.h`, and rename ``led``
in these places:

* :file:`CMakeLists.txt`: the project name, the source files, the options and the
  script.
* :file:`Kconfig`: ``APP_LED_SHELL``, ``APP_LED_LUA`` and their texts.
* :file:`src/led_shell.c` and :file:`src/led_lua.c`: the file names, the included
  header, the command and the table.
* :file:`scripts/blink.lua`.
* :file:`prj.conf`: the driver that your service needs.
* :file:`tests.yaml`: the names, and the ``filter`` and ``depends_on`` for ``led0``.
* :file:`pytest/test_led.py` and :file:`README.rst`.

Next steps
**********

* :ref:`script_howto_service_functions` has all rules for a binding.
* :ref:`script_howto_wait` shows how a script waits for a service.
