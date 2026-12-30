.. _script_howto_telemetry:

See the events of a script in the telemetry
===========================================

The :ref:`telemetry` sends the measured values of a device to a PC. With the events of a
script on the same timebase, you see which step of the script belongs to which part of a
curve.

#. Enable :kconfig:option:`CONFIG_TELEMETRY`. The events of the scripts are then on, see
   :kconfig:option:`CONFIG_SCRIPT_TELEMETRY`.

#. Set :kconfig:option:`CONFIG_SYS_CLOCK_TICKS_PER_SEC` to 1000 or more. All times are
   multiples of one tick. With the default of |zephyr:board:mps2| and
   |zephyr:board:native_sim|, this is 10 ms.

#. Call ``print`` at the important steps of the script:

   .. code-block:: lua

      heater.set(60)
      wait_until(function() return heater.get() >= 60 end)
      print("warm")

   Use the same text in each run. Then you can find the same step in two runs.

A run gives these events, all with the source ``script``:

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Kind
     - Value
   * - ``run``
     - Number of the run since the start of the device. The record of the runs has its
       own numbers, see :ref:`script_howto_log`.
   * - ``start``
     - Name of the script, or null after its end. For the prompt, the kind is ``prompt``.
   * - ``param``
     - One value of a parameter, for example ``volume=3``. Each declared parameter
       gives one event, also with its default, see :ref:`script_howto_params`.
   * - ``params``
     - All values in one text, for example ``label="test 2" volume=3``, or null
       without parameters.
   * - ``print``
     - The text, with the time of the call.
   * - ``error``
     - The error message, only after an error.
   * - ``end``
     - ``done``, ``failed``, ``stopped``, ``aborted`` or ``refused``.

* The script never waits for the telemetry. If it prints faster than the reader reads, some
  lines are lost, and the reader gets their number.
* All of them except ``print`` and ``param`` are states. At the start of a run, ``error``,
  ``params`` and ``end`` change to null. If the reader is very slow, changes of
  states can be lost too. Then it gets only the last value of each state later,
  and a complete short run can be missing. Compare the numbers of the runs to
  find such a gap.
* A reader that connects during a run gets the states in the first message, thus it knows
  the name and the start time. If a run starts while the service makes this message, it can
  have the new name and the ``end`` of the run before. Compare the times: an ``end`` before the
  time of ``start`` belongs to an older run.
* A text ends after :kconfig:option:`CONFIG_TELEMETRY_TEXT_SIZE` bytes, or at the first zero
  byte. Each byte that is not UTF-8 becomes ``?``.
* The values have the form of the record of runs, see :ref:`script_howto_log`. Texts are in
  quotes. So a text that ends with ``...`` without a closing quote is cut. ``params``
  is often cut before the events ``param``, because it has all values in one text. To
  see more, increase :kconfig:option:`CONFIG_TELEMETRY_TEXT_SIZE`. Many parameters also
  need a larger :kconfig:option:`CONFIG_TELEMETRY_EVENT_BUFFER_SIZE`, or some events are
  lost.
* The events ``param`` can also use the part of the event buffer for the states.
  So many lines of ``print`` before the check do not push them out.
* In the prompt, only ``print`` gives an event of an input. Results and errors of an input do
  not. A script that the prompt loaded has the events of its parameters.

The sample :ref:`telemetry-sample` shows these events with the file :file:`script.conf`.

Time for a print
****************

The script does not wait for the reader, but both use the same CPU. We measured a script with
10000 ``print`` calls of 37 characters, on an emulated Cortex-M3 with 31 million instructions
per second, without a console:

.. list-table::
   :header-rows: 1
   :widths: 75 25

   * - Configuration
     - Time
   * - without :kconfig:option:`CONFIG_SCRIPT_TELEMETRY`
     - 650 ms
   * - no reader
     - 790 ms
   * - a reader that does not read, so most lines are lost
     - 880 ms
   * - a reader with a higher priority that reads all lines
     - 2840 ms

* The last row is the normal case, because the engine has the low priority 14 by default, see
  :kconfig:option:`CONFIG_SCRIPT_THREAD_PRIORITY`. It adds approximately 0.2 ms to each
  ``print``. A script that waits between its lines, for example with ``sleep``, hardly
  changes.
* A reader with the same or a lower priority gets little or no time while a script
  calculates. Then many lines are lost.
