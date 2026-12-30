.. _script_howto_params:

Run a script with other values
==============================

A script declares its parameters in the table ``params``. A start can give other
values than the defaults. So the same script runs with different values.

Declare the parameters
**********************

.. code-block:: lua

   params = {
       volume = { 5, unit = "ml", min = 1, max = 20, whole = true, help = "Liquid of one dose" },
       doses = { 1, min = 1, max = 5, whole = true },
       label = "test",   -- short form: only a default
   }

   function main()
       for dose = 1, params.doses do
           pump.move(params.volume)
           wait_until(pump.finished)
           print(params.label, dose, params.volume .. " ml")
       end
   end

Declare ``params`` outside of all functions. After these lines and before
``setup()``, the engine checks the table and the values of the run. Then it
replaces each declaration with its value. So in ``setup()``, ``main()`` and
``teardown()``, ``params.volume`` is the value. A script with parameters needs
``main()``.

A program on a PC can read the declaration from the text of the script, without
running it. For this, keep these rules. The engine cannot check them.

* The file has one statement ``params = { ... }``, outside of all functions.
* In the table, write only literals: numbers, texts, ``true``, ``false`` and
  tables of these. Do not use calculations, variables or function calls.

A compiled script has no text. There the program needs the source file.

A declaration has these fields:

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Field
     - Content
   * - first value
     - The default. It is necessary. It is a number, a text, ``true`` or
       ``false``.
   * - ``unit``
     - Text for the unit. The engine does not use it.
   * - ``min``, ``max``
     - Limits of a number. Both are part of the range.
   * - ``whole``
     - With ``true``, the number must be a whole number, for example for a count.
       The pump of this example takes only whole numbers.
   * - ``help``
     - Text for a user. The engine does not use it.

A name has 1 to 32 letters, digits and ``_``, and does not start with a digit.
A script can have up to :kconfig:option:`CONFIG_SCRIPT_PARAMS_MAX` parameters.

Types of the values
*******************

The default decides the type of a parameter:

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Default
     - Values
   * - ``5``
     - Any number. A whole value arrives as an integer, so ``print`` shows ``3``.
       A value with a fraction arrives as a float.
   * - ``5.0``
     - Any number. The script always gets a float, so ``print`` shows ``3.0``.
   * - ``5`` with ``whole = true``
     - A whole number. The script gets an integer. A fraction such as ``2.5`` is
       an error. From the shell, write no point and no exponent.
   * - ``"test"``
     - A text
   * - ``true``
     - ``true`` or ``false``

A number must be finite and must fit into the numbers of Lua in the firmware. By
default, these have 32 bits, see :kconfig:option:`CONFIG_LUA_INTEGER_64BIT` and
:kconfig:option:`CONFIG_LUA_FLOAT_64BIT`. A number with a fraction can lose
digits there. A very small number, for example ``1e-50``, becomes ``0.0``
without an error.

A whole value that does not fit into an integer of Lua arrives as a float, without
an error. For example, with 32 bits and the default ``5``, the value
``3000000001`` becomes ``3e+09``. With ``whole = true``, such a value is refused.

A text cannot contain a zero byte.

Start from the shell
********************

.. code-block:: console

   uart:~$ script start dose
   [dose] test	1	5 ml
   script dose: done after 580 ms, highest memory use 17000 bytes
   uart:~$ script start dose volume=3 doses=2 label="test 2"
   [dose] test 2	1	3 ml
   [dose] test 2	2	3 ml
   script dose: done after 690 ms, highest memory use 17000 bytes
   uart:~$ script start dose volume=30
   dose: parameter volume: more than the maximum 20
   script dose: refused after 70 ms, highest memory use 16000 bytes

The shell removes quotes, so ``volume="3"`` is the same as ``volume=3``. The
declaration says how to read each value. For a number, write decimal digits, for
example ``-3``, ``2.5`` or ``1e3``. Hexadecimal numbers are not possible.

Use quotes for a text with spaces. Inside quotes, write ``\"`` for a quote.
Outside quotes, the shell removes each ``\``.

The shell takes only ASCII characters. It drops other characters, for example
``ü``, without a message. So give a text with such characters from C.

The shell limits the length of a command to
:kconfig:option:`CONFIG_SHELL_CMD_BUFF_SIZE` and the number of words to
:kconfig:option:`CONFIG_SHELL_ARGC_MAX`. It ignores the characters after the
longest length.

Errors
******

A wrong value or declaration ends the run before ``setup()``. ``setup()`` and
``main()`` do not run. ``teardown()`` runs as after each error. The result tells
who must change something:

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Result
     - Reason
   * - ``refused``
     - A value of the start does not fit: an unknown name, a name that comes two
       times, a wrong type, or a number outside the limits. Start the script
       again with other values. The result is ``refused`` also if ``teardown()``
       then has an error. But the result is ``aborted`` if ``teardown()`` reaches
       its time limit.
   * - ``failed``
     - The script is wrong: for example a wrong declaration, or ``params``
       without ``main()``. This is also the result of an error in ``main()``.

After a wrong value, ``params`` holds the defaults in ``teardown()``. After a wrong
declaration, ``params`` stays as you wrote it, so ``params.volume`` can be a table.
It also does so if the run ends before the check, for example after an error in the
lines outside of all functions. A ``teardown()`` that must always work does not
use ``params``.

An unknown name is an error, also for a script without ``params``.

Start from C
************

:c:func:`script_start_params` starts a script with values. The engine copies
them:

.. code-block:: c

   const struct script_param values[] = {
           script_param_integer("volume", 3),
           script_param_text("label", "test 2"),
   };
   uint32_t number;
   int rc = script_start_params(script_find("dose"), values, ARRAY_SIZE(values), &number);

:c:func:`script_fs_start_params` does the same for a script in a file. The names
and texts of one start need at most
:kconfig:option:`CONFIG_SCRIPT_PARAMS_SIZE` bytes.

To read the values of each run, register a listener with
:c:macro:`SCRIPT_LISTENER_PARAMS_DEFINE`. It gets the values of all declared
parameters, also the defaults. A script can change ``params`` later, and the
listener does not see this.

The record of runs and the telemetry show the values of each run, see
:ref:`script_howto_log` and :ref:`script_howto_telemetry`.

Cost
****

:kconfig:option:`CONFIG_SCRIPT_PARAMS` is on by default. On
|zephyr:board:mps2|, the sample :ref:`script-tour-sample` needs about 5 KB of
flash and 1.2 KB of RAM for it. A script without ``params`` needs less than
100 bytes more of its heap.

Without this option, a script with a table ``params`` fails before ``setup()``
with the message ``params needs CONFIG_SCRIPT_PARAMS``.
