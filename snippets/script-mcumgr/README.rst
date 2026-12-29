.. _snippet-script-mcumgr:

Send scripts with MCUmgr (script-mcumgr)
########################################

Overview
********

This snippet lets a PC send scripts of the :ref:`script engine <script>` to a
device with MCUmgr. The shell and MCUmgr use the same serial port. The snippet
enables:

* the littlefs file system and the scripts from files
  (:kconfig:option:`CONFIG_SCRIPT_FS`),
* MCUmgr through the shell,
* the upload of scripts (:kconfig:option:`CONFIG_SCRIPT_MCUMGR`). It is the only
  command of the MCUmgr file system group,
* the MCUmgr parameters command of the OS group. A client asks for the size of a
  packet with it. The device refuses the reset command of this group
  (:kconfig:option:`CONFIG_SCRIPT_MCUMGR_NO_RESET`).

The snippet does not go together with
:kconfig:option:`CONFIG_MCUMGR_GRP_FS`. The build fails with both.

Your application must enable the engine (:kconfig:option:`CONFIG_SCRIPT`) and
the shell, and it must mount a file system, so that the folder
:kconfig:option:`CONFIG_SCRIPT_FS_PATH` can exist.

.. warning::

   There is no protection against others on the same port. Each person who can
   write to the port can send and start scripts.

Programming
***********

Add the snippet when you build, for example:

.. zephyr-app-commands::
   :app: bridle/samples/script/upload
   :board: native_sim
   :snippets: "script-mcumgr"
   :west-args: -p
   :goals: build
   :compact:

The module ``zcbor`` is necessary. Get it once with :command:`west update`.
