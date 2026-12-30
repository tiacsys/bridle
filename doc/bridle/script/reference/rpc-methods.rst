.. _script_reference_rpc:

RPC methods
===========

The option :kconfig:option:`CONFIG_SCRIPT_RPC` adds the group ``script`` to the RPC service. A
client gets the types, units and help texts from the device.

.. list-table::
   :header-rows: 1
   :widths: 20 25 35 20

   * - Method
     - Parameters
     - Result
     - Access
   * - ``list``
     - ``index``
     - ``name``, ``file``, ``size``, ``version``
     - reads
   * - ``start``
     - ``name``, ``values``
     - ``run``, ``boot``
     - controls
   * - ``stop``
     - ``run``
     -
     - always
   * - ``abort``
     - ``run``
     -
     - always
   * - ``status``
     -
     - ``running``, ``run``, ``boot``, ``name``
     - reads
   * - ``result``
     - ``run``
     - ``name``, ``result``, ``error``, ``duration``, ``version``, ``boot``
     - reads
   * - ``begin``
     - ``name``, ``size``, ``crc``
     -
     - controls
   * - ``write``
     - ``offset``, ``data``
     -
     - controls
   * - ``finish``
     -
     -
     - controls
   * - ``delete``
     - ``name``
     -
     - controls

``values`` can be missing. The last four methods need :kconfig:option:`CONFIG_SCRIPT_FS`.

``list``
********

``list`` returns one script for each index, from 0. After the last one, it returns the error
``not_found``. A script in a file hides a script of the firmware with the same name. A file that
cannot be loaded, for example an empty one, hides it too: ``start`` then returns ``failed``.

``size`` is the number of bytes of the text, and ``version`` is its CRC-32 (IEEE 802.3), as the
run log shows it. It is the value that ``begin`` takes as ``crc``. Thus a program knows without a
new transfer whether the device has its script. For a compiled script of the firmware, both are
about the compiled form. ``version`` is 0 for a file that cannot be loaded. ``size`` is then 0 for
an empty or a too large file, and the size of the file after a read error.

If a script is added or removed between two calls, the indexes move. A name can then come two
times or be missing. Read the list again in this case.

``status`` and ``result``
*************************

``status`` gives the number of the script that runs, or else of the last run. When ``running``
is false, ``result`` has the result of this run. For a short time after the end of a script,
``running`` is still true, and ``stop`` and ``abort`` already return ``not_found``.

``version`` of ``result`` is the CRC-32 of the text that ran. Use it only when ``result`` has a
value: it can be 0 in the first moment of a run.

``result`` is ``done``, ``failed``, ``stopped``, ``aborted`` or ``refused``. It has no value while
the script runs. The method also knows the runs from the shell. It returns these errors:

* ``not_found``: there is no run with this number since the start of the device.
* ``bad_state``: the result is not kept any more.

The device keeps the last 4 results in RAM. With :kconfig:option:`CONFIG_SCRIPT_LOG`, it reads
older ones from :ref:`the run log <script_howto_log>`, as far as the log reaches
(:kconfig:option:`CONFIG_SCRIPT_LOG_RECORDS`). An error message from the log is cut after 60
bytes.

Errors
******

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Method
     - Errors
   * - ``list``
     - ``not_found``, ``failed``
   * - ``start``
     - ``busy``, ``not_found``, ``bad_param``, ``out_of_range``, ``failed``
   * - ``stop``, ``abort``
     - ``not_found``: this run does not run. ``out_of_range``: ``run`` is 0.
   * - ``result``
     - ``not_found``, ``bad_state``, ``out_of_range``: ``run`` is 0
   * - ``begin``
     - ``busy``, ``bad_param``, ``out_of_range``: ``size`` is 0 or too large, ``failed``
   * - ``write``
     - ``busy``, ``bad_state``, ``out_of_range``, ``failed``
   * - ``finish``
     - ``busy``, ``bad_state``, ``failed``
   * - ``delete``
     - ``busy``, ``not_found``, ``failed``
