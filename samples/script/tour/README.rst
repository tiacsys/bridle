.. _script-tour-sample:

Script Tour
###########

Run and end Lua scripts from the shell.

Overview
********

The firmware contains these scripts:

* :file:`hello.lua` prints a line.
* :file:`error.lua` has an error.
* :file:`teardown.lua` switches a heater off after an error.
* :file:`wait.lua` waits for a pump, first with success and then with a timeout.
* :file:`parallel.lua` controls the pump and the heater side by side.
* :file:`background.lua` switches the heater on and off while the pump moves.
* :file:`timer.lua` gives the pump a fixed time, first enough and then too short.
* :file:`dose.lua` moves liquid with the volume and the number of doses of the
  run, see :ref:`script_howto_params`.
* :file:`cycle.lua` controls the pump and the heater until you end it.
* :file:`hang.lua` calculates until you end it.

The heater is a variable in :file:`src/heater.c`. The pump in :file:`src/pump.c`
needs 100 ms for each ml. The files :file:`src/heater_lua.c` and
:file:`src/pump_lua.c` make them available to the scripts.

The commands ``script status`` and ``script trace on`` show what a script does, see
:ref:`script_howto_watch`. With ``script repl``, you type Lua on the device, see
:ref:`script_howto_prompt`.

The tutorial :ref:`script_tutorial_first_script` uses this sample.

Requirements
************

The sample needs approximately 175 KB of flash and 58 KB of RAM on
|zephyr:board:mps2|. It uses no peripherals except the console.

The automatic tests use the following platforms (located
in :bridle_file:`samples/script/tour/tests.yaml`):

.. table-from-tests-yaml::

Building and Running
********************

* As emulation of |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/script/tour
     :build-dir: script-tour-mps2
     :board: mps2/an385
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Exit QEMU by pressing :kbd:`CTRL+A` :kbd:`x`.

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/script/tour
     :build-dir: script-tour-native_sim
     :board: native_sim
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: The program prints the name of a terminal device, for example
     ``/dev/pts/3``. Connect a terminal program to it. Press :kbd:`CTRL+C` to
     stop the program.

Without the parser of Lua
*************************

With ``-DCONFIG_LUA_PARSER=n``, the build compiles the scripts, and the firmware
is smaller. The sample behaves the same, see :ref:`script_howto_compiled`.

Sample Output
=============

On |zephyr:board:mps2|:

.. code-block:: console

   uart:~$ script start hello
   [hello] Hello from Lua
   script hello: done after 50 ms, highest memory use 13228 bytes
   uart:~$ script start error
   [error] low	10
   error:7: attempt to perform arithmetic on a nil value (field 'high')
   script error: failed after 60 ms, highest memory use 13664 bytes
   uart:~$ script start teardown
   [teardown] power	20
   [teardown] power	0
   teardown:10: the test failed
   script teardown: failed after 60 ms, highest memory use 15788 bytes
   uart:~$ script start wait
   [wait] the pump moves 5 ml
   [wait] ready
   [wait] the pump moves 100 ml
   wait:12: timeout after 1 s
   script wait: failed after 1580 ms, highest memory use 15500 bytes
   uart:~$ script start parallel
   [parallel] power	20
   [parallel] power	60
   [parallel] power	100
   [parallel] heater ready
   [parallel] pump ready
   [parallel] both ready
   script parallel: done after 580 ms, highest memory use 17284 bytes
   uart:~$ script start background
   [background] ready	true
   [background] power	0
   script background: done after 570 ms, highest memory use 16284 bytes
   uart:~$ script start timer
   [timer] 1 s is over
   [timer] timer:8: warning: timer of 0.1 s expired 0.40 s before join()
   [timer] late	true
   script timer: done after 1600 ms, highest memory use 15860 bytes
   uart:~$ script start dose volume=3 doses=2 label="test 2"
   [dose] test 2	1	3 ml
   [dose] test 2	2	3 ml
   script dose: done after 690 ms, highest memory use 16796 bytes
   uart:~$ script start cycle
   uart:~$ script status
   script cycle: main
     line 21: waits in parallel
     line 7: waits in sleep
     line 16: waits in wait_until
   garbage collection: 1 complete, longest pause 362 us
   memory: 16816 of 32768 bytes used, highest use 16816 bytes
   uart:~$ script stop
   script cycle: stopped after 2000 ms, highest memory use 16816 bytes
   uart:~$ script start hang
   [hang] power	20
   uart:~$ script stop
   [hang] power	0
   script hang: stopped after 1000 ms, highest memory use 14920 bytes
   uart:~$ script repl
   lua> 6 * 7
   42
   lua> heater.set(20)
   lua> heater.get()
   20
