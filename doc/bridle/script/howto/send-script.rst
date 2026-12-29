.. _script_howto_send:

Send a script to the device
===========================

You can change a script without a new firmware. The script is a file on the
device, and you send it with MCUmgr through the serial port of the shell. The
sample :ref:`script-upload-sample` shows the steps.

.. warning::

   There is no protection against others on the same port. Each person who can
   write to the port can send and start scripts.

Prepare the firmware
********************

#. Get the module ``zcbor`` once:

   .. code-block:: console

      west update

#. Mount a file system in your application, for example a littlefs on
   :file:`/lfs` with a node ``zephyr,fstab`` in the devicetree. See
   :bridle_file:`samples/script/upload/boards/native_sim.overlay`.

#. Do not enable :kconfig:option:`CONFIG_MCUMGR_GRP_FS`. The upload of scripts
   replaces this group of MCUmgr, and the build fails with both.

#. Build with the snippet :ref:`snippet-script-mcumgr`:

   .. code-block:: console

      west build -b <board> -S script-mcumgr <application>

Send and start a script
***********************

#. Install :command:`smpmgr` on the PC:

   .. code-block:: console

      pip install smpmgr

#. Close your terminal program and send the file. The name of the file on the
   device sets the name of the script:

   .. code-block:: console

      smpmgr --port /dev/ttyACM0 file upload blink.lua /lfs/scripts/blink.lua

#. Start the script:

   .. code-block:: console

      uart:~$ script start blink

To send a new version, send the file again.

Rules
*****

* The path on the device is the folder
  :kconfig:option:`CONFIG_SCRIPT_FS_PATH`, the name of the script, and
  ``.lua``. MCUmgr cannot write other files, and it cannot read files.
* A name has 1 to 32 characters: letters, digits, ``_``, ``-`` and ``.``. The
  first character is not ``.``.
* The file contains Lua text, or a compiled script if the firmware has
  :kconfig:option:`CONFIG_SCRIPT_LUA_BYTECODE`, see
  :ref:`script_howto_compiled`.
* A file has at most :kconfig:option:`CONFIG_SCRIPT_FS_MAX_SIZE` bytes. The
  engine has a buffer of this size, and it copies the file into it before the
  start.
* A script of a file has priority over a script of the firmware with the same
  name. To get the script of the firmware back, remove the file, for example
  with ``fs rm`` (:kconfig:option:`CONFIG_FILE_SYSTEM_SHELL`).
* You can send a script while the same script runs. The running script does not
  change. The next start uses the new file.

If a transfer breaks off
************************

The device never runs a part of a script. It collects the data in the file
:file:`.upload` in the folder of the scripts. Only a complete file becomes the
script. The old script stays usable after a broken cable, a stopped
:command:`smpmgr`, a reset of the device, or a full file system. The file
:file:`.upload` stays until the next upload.

The device waits for the rest of a broken transfer for
:kconfig:option:`CONFIG_SCRIPT_MCUMGR_IDLE_TIMEOUT_MS` milliseconds, 3 seconds
by default. During this time it refuses a new upload with the error ``EBUSY``.
Wait, then send the file again.

This needs a file system that replaces a file in one step when it renames a
file. littlefs does this.

The file system needs space for the old script and for the new script.

The device opens and closes the file for each packet, so that no file stays open
when a transfer breaks off. This costs flash: a file of 8000 bytes in 32 packets
needed 39 block erases with littlefs, and one write of the same file needs 9.

Two clients at the same time
****************************

A packet of MCUmgr does not tell which client sent it. So the device accepts
only one upload at a time, and only from the transport that started it. One case
stays: a client pauses for longer than the time above, a second client on the
same port starts an upload of a file with the same name and size, and then the
first client continues. The script can then contain data of both. Do not let two
programs write to one port.

Somebody who can write to the port can also block all uploads on purpose, with
one packet every few seconds.

Other ways to get a file to the device
**************************************

The engine does not use MCUmgr. It runs each file in the folder. If your
application writes the files itself, write to another file first, and call
:c:func:`script_fs_install` when the file is complete.
