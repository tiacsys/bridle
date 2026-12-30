.. _script_tutorial_first_script:

Your first script
=================

In this tutorial, you write a script, start it from the shell, and end it when it
hangs. The script controls a heater. The heater is only a variable, so you need no
hardware. The emulator QEMU runs the firmware.

Run the sample
**************

#. Fetch the Lua sources:

   .. code-block:: console

      $ west update lua

#. Build and run the sample :ref:`script-tour-sample`:

   .. zephyr-app-commands::
      :app: bridle/samples/script/tour
      :build-dir: script-tour
      :board: mps2/an385
      :west-args: -p
      :goals: run
      :host-os: unix

#. Start the script ``hello``:

   .. code-block:: console

      uart:~$ script start hello
      [hello] Hello from Lua
      script hello: done after 50 ms, highest memory use 13200 bytes

   Each line of a script starts with its name. The last line is the report of the
   engine.

#. Press :kbd:`CTRL+A` :kbd:`x` to exit QEMU.

Write a script
**************

#. Write this line to the new file
   :file:`bridle/samples/script/tour/scripts/first.lua`:

   .. code-block:: lua

      print("My first script")

#. Add the file to :file:`bridle/samples/script/tour/CMakeLists.txt`:

   .. code-block:: cmake

      bridle_script(
        scripts/background.lua
        scripts/cycle.lua
        scripts/error.lua
        scripts/first.lua
        ...
      )

#. Build and run the sample again:

   .. code-block:: console

      $ west build -d build/script-tour -t run

#. Start your script:

   .. code-block:: console

      uart:~$ script start first
      [first] My first script
      script first: done after 50 ms, highest memory use 13200 bytes

Control the heater
******************

#. Replace the content of :file:`first.lua`:

   .. code-block:: lua

      function main()
          local power = 0
          while power < 50 do
              power = power + 10
              heater.set(power)
          end
          print("power", heater.get())
      end

      function teardown()
          heater.set(heater.OFF)
          print("power", heater.get())
      end

#. Build, run, and start the script again:

   .. code-block:: console

      uart:~$ script start first
      [first] power	50
      [first] power	0
      script first: done after 70 ms, highest memory use 14824 bytes

The engine calls ``main()`` first and ``teardown()`` at the end.

End a script that hangs
***********************

#. Delete the line ``power = power + 10``. The loop now has no end.

#. Build, run, and start the script again. It prints nothing, but the shell still
   works:

   .. code-block:: console

      uart:~$ script start first
      uart:~$ script list
      background
      cycle
      error
      first (running)
      hang
      hello
      parallel
      teardown
      timer
      wait
      memory: 14740 of 32768 bytes used, highest use 14740 bytes

#. Stop the script. The engine calls ``teardown()``, and the heater is off:

   .. code-block:: console

      uart:~$ script stop
      [first] power	0
      script first: stopped after 2000 ms, highest memory use 14740 bytes

You wrote a script that controls a service, and you ended it safely.

Next steps
**********

* :ref:`script_howto_end_script` shows the difference between ``stop`` and
  ``abort``.
* :ref:`script_howto_wait` shows how a script waits and does things side by side.
* :ref:`script_howto_service_functions` makes your own service available to
  scripts.
* :ref:`script_explanation_run` describes what the engine does.
