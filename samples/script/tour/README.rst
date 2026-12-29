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
* :file:`hang.lua` runs until you end it.

The heater is a variable in :file:`src/heater.c`. The file :file:`src/heater_lua.c`
makes it available to the scripts.

The tutorial :ref:`script_tutorial_first_script` uses this sample.

Requirements
************

The sample needs approximately 158 KB of flash and 52 KB of RAM on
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

Sample Output
=============

On |zephyr:board:mps2|:

.. code-block:: console

   uart:~$ script start hello
   [hello] Hello from Lua
   script hello: done after 20 ms, highest memory use 11572 bytes
   uart:~$ script start error
   [error] low	10
   error:7: attempt to perform arithmetic on a nil value (field 'high')
   script error: failed after 10 ms, highest memory use 12064 bytes
   uart:~$ script start teardown
   [teardown] power	20
   [teardown] power	0
   teardown:10: the test failed
   script teardown: failed after 0 ms, highest memory use 14160 bytes
   uart:~$ script start hang
   [hang] power	20
   uart:~$ script stop
   [hang] power	0
   script hang: stopped after 1000 ms, highest memory use 13292 bytes
