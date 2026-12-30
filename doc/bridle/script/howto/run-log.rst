.. _script_howto_log:

See which scripts ran
=====================

The engine can keep a record of each run in files. The record is also there
after a restart.

.. code-block:: console

   uart:~$ script log
     #  script       version  restart start  duration  result
     7  heat         5b1c9e02   3 00:04:10     61.2 s  done
     8  heat         5b1c9e02   3 00:07:31      3.4 s  failed: heat:4: the sensor failed
     9  heat         77a0c3d1   4 00:00:12      0.0 s  no end
    10  dose         020d4c45   4 00:00:20      0.6 s  done
        params: doses=2 label="test 2" volume=3

Enable the records
******************

Set :kconfig:option:`CONFIG_SCRIPT_LOG`. The application mounts the file system,
as for scripts in files, see :ref:`script_howto_send`. The folder is
:kconfig:option:`CONFIG_SCRIPT_LOG_PATH`, and
:kconfig:option:`CONFIG_SCRIPT_LOG_RECORDS` is the number of records. A new
record replaces the oldest one. After a change of this number, old records can
be hidden and their numbers used again, so remove the folder then.

The records need approximately 2 KB of flash and 1 KB of RAM. With
:kconfig:option:`CONFIG_SCRIPT_PARAMS`, the values need about 2 KB of flash
more.

The fields
**********

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Field
     - Content
   * - ``#``
     - Number of the run
   * - ``script``
     - Name. A name of more than 32 characters ends with ``...``.
   * - ``version``
     - CRC-32 of the content that ran. The same content gives the same version,
       in the firmware and in a file. A compiled script has the version of its
       compiled form. So a text and its compiled form have two versions.
   * - ``restart``
     - Number of the start of the device
   * - ``start``
     - Time since the start of the device. If the clock of the device is set,
       the date follows.
   * - ``result``
     - ``done``, ``failed``, ``stopped``, ``aborted`` or ``refused``, and the
       message of an error. A message of more than 60 characters ends with
       ``...``.
       ``running`` is the script that runs now. ``no end`` means that there is
       no record of the end, for example after a restart during the run.
       ``(prompt)`` after the result means that the run was a prompt, see
       :ref:`script_howto_prompt`. Its name is the script that it loaded, or
       ``repl`` with the version 0. A prompt without an end has no such mark.
   * - ``params``
     - In a line of its own: the values of the parameters, also the defaults, see
       :ref:`script_howto_params`. Texts are in quotes, with the escapes ``\"``,
       ``\\``, ``\n``, ``\r``, ``\t`` and ``\xNN``. A list of more than
       :kconfig:option:`CONFIG_SCRIPT_LOG_PARAMS_SIZE` bytes ends with ``...``.
       A run with the result ``refused`` has no values, only the error.

A function in C reads the records, see :ref:`script_reference_c_api`.

Limits
******

* This is a help for development and service. It is **not** a protected audit
  trail: whoever can write the file system can change the records.
* A record never prevents a script. If the engine cannot write it, the script
  runs, the log gives a warning, and ``script log`` shows the number of lost
  records. A run can then show ``no end``.
* The engine writes before and after each run, in its own thread. So the next
  script starts after the record is there.
* If littlefs cannot mount a damaged file system, it formats it. The records
  are then gone.

Wear of the flash
*****************

Each run writes two or three small files. A run with parameters also writes one
file for each 60 bytes of the values. A test with a littlefs on a simulated
flash with blocks of 1 KiB measured this:

.. list-table::
   :header-rows: 1
   :widths: 40 30 30

   * - Run
     - Bytes written
     - Blocks erased
   * - Without an error
     - approximately 160
     - 1 in 6 runs
   * - With an error
     - approximately 270
     - 1 in 4 runs
   * - With 240 bytes of values
     - approximately 900
     - 17 in 20 runs

With such long values, 64 records do not fit into a file system of 64 KB, and
records get lost. The default of 16 records fits. With the default of
:kconfig:option:`CONFIG_SCRIPT_LOG_PARAMS_SIZE`, the values also need about
0.6 KB of RAM.

Each start of the device writes one more small file. A script that runs all the
time in short runs wears the flash: for example, one run each second erases
approximately 15,000 blocks each day. Disable the records for such a use.

littlefs keeps a file of up to 64 bytes with the data of the folder, if its
``cache-size`` is 64 bytes or more. With a smaller cache, each record needs a
block of its own, and there are more erases.

Who can read the records
************************

MCUmgr receives only scripts, see :ref:`script_howto_send`. It cannot read the
records. A shell reads them with ``script log``, and the file system shell reads
the files. The group "shell" of MCUmgr (:kconfig:option:`CONFIG_MCUMGR_GRP_SHELL`)
gives both to a client, so enable it only if the client may see the records.
