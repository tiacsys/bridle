.. _script-upload-sample:

Script Upload
#############

Send a script to the device with MCUmgr and run it.

Overview
********

The firmware contains one script with the name ``blink``. You send the file
:file:`scripts/blink.lua` to the device. It takes the place of the script of
the firmware.

The snippet :ref:`snippet-script-mcumgr` adds the file system and MCUmgr. The
shell and MCUmgr use the same serial port. The devicetree overlays of the
sample mount a littlefs on :file:`/lfs`.

The how-to guide :ref:`script_howto_send` explains the steps and the limits.

Requirements
************

The sample uses a simulated flash. On |zephyr:board:mps2|, the files are in RAM
and are lost after a reset. |zephyr:board:native_sim| keeps them in a file. The
sample needs approximately 210 KB of flash and 169 KB of RAM on
|zephyr:board:mps2|. 96 KB of this RAM are the simulated flash.

Get the module ``zcbor`` once, and install :command:`smpmgr` on the PC:

.. code-block:: console

   west update
   pip install smpmgr

The automatic tests use the following platforms (located
in :bridle_file:`samples/script/upload/tests.yaml`):

.. table-from-tests-yaml::

Building and Running
********************

* As emulation of |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/script/upload
     :build-dir: script-upload-mps2
     :board: mps2/an385
     :snippets: "script-mcumgr"
     :west-args: -p
     :goals: build
     :host-os: unix

  Start QEMU with a terminal device for the serial port:

  .. code-block:: console

     qemu-system-arm -cpu cortex-m3 -machine mps2-an385 -nographic -vga none \
        -monitor none -serial pty -kernel script-upload-mps2/zephyr/zephyr.elf

  .. hint:: Press :kbd:`CTRL+C` to exit QEMU.

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/script/upload
     :build-dir: script-upload-native_sim
     :board: native_sim
     :snippets: "script-mcumgr"
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Press :kbd:`CTRL+C` to exit the program.

Both programs print the name of a terminal device, for example
:file:`/dev/pts/2`. Use this name in the next steps.

Sample Output
*************

#. Connect a terminal program to the device and show the scripts:

   .. code-block:: console

      uart:~$ script list
      blink (firmware)
      memory: 0 of 32768 bytes used, highest use 0 bytes

#. Close the terminal program. Only one program can use the port. Send the file:

   .. code-block:: console

      smpmgr --port /dev/pts/2 file upload \
         bridle/samples/script/upload/scripts/blink.lua /lfs/scripts/blink.lua

#. Connect the terminal program again and start the script:

   .. code-block:: console

      uart:~$ script list
      blink (firmware, hidden by a file)
      blink (file)
      memory: 0 of 32768 bytes used, highest use 0 bytes
      uart:~$ script start blink
      [blink] blink	1
      [blink] blink	2
      [blink] blink	3
      script blink: done after 10 ms, highest memory use 13888 bytes

#. Show the record of the runs, see :ref:`script_howto_log`:

   .. code-block:: console

      uart:~$ script log
        #  script       version  restart start  duration  result
        1  blink        c97359b8   1 00:01:12      0.0 s  done

#. To get the script of the firmware back, remove the file:

   .. code-block:: console

      uart:~$ fs rm /lfs/scripts/blink.lua
