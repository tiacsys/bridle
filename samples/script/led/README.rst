.. _script-led-sample:

Script LED
##########

A template that connects a service to the shell and to scripts.

Overview
********

Copy this sample to give the functions of your own service to scripts. The tutorial
:ref:`script_tutorial_own_binding` shows the steps.

The service in :file:`src/led.c` drives the LED with the devicetree alias ``led0``.
It contains no code for the shell or for scripts. Each binding is one file with a
Kconfig option of its own, so that you can leave it out:

.. list-table::
   :header-rows: 1

   * - Binding
     - File
     - Option
   * - Shell command ``led``
     - :file:`src/led_shell.c`
     - ``CONFIG_APP_LED_SHELL``
   * - Lua table ``led``
     - :file:`src/led_lua.c`
     - ``CONFIG_APP_LED_LUA``

The shell takes a period in milliseconds, a script takes it in seconds:

.. list-table::
   :header-rows: 1

   * - Shell
     - Lua
     - Effect
   * - ``led on``, ``led off``
     - ``led.on()``, ``led.off()``
     - Switch the LED. This ends a blinking.
   * - ``led blink <count> <period in ms>``
     - ``led.blink(count, period)``
     - Start to blink, 1 to 100 times with a period of 0.02 to 10 s. The LED is on in
       the first half of each period. The command does not wait.
   * - ``led status``
     - ``led.is_on()``, ``led.finished()``
     - Show the state. ``led.finished()`` is true if the LED does not blink, also
       after a command from the shell ended the blinking. After a fault of the GPIO
       driver, they show or raise an error until the next command.

The script :file:`scripts/blink.lua` blinks the LED:

.. literalinclude:: scripts/blink.lua
   :language: lua

Requirements
************

The board needs an LED with the devicetree alias ``led0``. You need no hardware for
|zephyr:board:native_sim|, which has an emulated LED, and for |zephyr:board:mps2|,
where QEMU emulates the LED. The sample needs approximately 163 KB of flash and 53 KB
of RAM on |zephyr:board:mps2|.

The automatic tests use the following platforms (located
in :bridle_file:`samples/script/led/tests.yaml`):

.. table-from-tests-yaml::

The tests in :ref:`tests-samples-script-led` check the pin of the LED.

Building and Running
********************

* As emulation of |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/script/led
     :build-dir: script-led-mps2
     :board: mps2/an385
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Exit QEMU by pressing :kbd:`CTRL+A` :kbd:`x`. QEMU does not keep real
     time, so a blinking ends early.

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/script/led
     :build-dir: script-led-native_sim
     :board: native_sim
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: The program prints the name of a terminal device, for example
     ``/dev/pts/3``. Connect a terminal program to it. Press :kbd:`CTRL+C` to
     stop the program.

* On a board with an LED, for example the Raspberry Pi Pico:

  .. zephyr-app-commands::
     :app: bridle/samples/script/led
     :build-dir: script-led-rpi_pico
     :board: rpi_pico
     :west-args: -p
     :goals: flash
     :host-os: unix

Sample Output
=============

On |zephyr:board:mps2|:

.. code-block:: console

   uart:~$ script start blink
   [blink] blinked 5 times
   script blink: done after 2150 ms, highest memory use 14464 bytes
   uart:~$ led on
   uart:~$ led status
   on
   uart:~$ led off
   uart:~$ led status
   off
   uart:~$ led blink 0 100
   the count must be 1 to 100, the period 20 to 10000 ms
