.. _script_explanation_lua_differences:

Differences from standard Lua
=============================

|BRIDLE| does not change the Lua sources. It selects a configuration for small
devices. As a result, some scripts from a PC behave differently on a device.

Numbers
*******

Standard Lua uses 64 bits for integers and for floats. |BRIDLE| uses 32 bits by
default, because they need less memory, and many devices calculate 32-bit floats
in hardware.

* The largest integer is 2147483647. Larger results wrap around. For example, a
  count of milliseconds overflows after about 25 days.
* A float has a precision of approximately seven decimal digits. For example,
  ``16777216.0 + 1.0`` gives ``16777216.0``.

You can select 64 bits for integers and floats independently.

Libraries
*********

* The libraries ``io``, ``os`` and ``package`` are not available. Thus a script
  cannot use ``require``.
* The libraries ``utf8``, ``coroutine`` and ``debug`` are off by default.
  The script engine never offers ``coroutine`` to a script. Use ``parallel`` and
  ``spawn`` instead, see :ref:`script_howto_wait`.
* The functions ``dofile`` and ``loadfile`` do not work yet, because Lua has no
  access to the file system. ``dofile`` raises an error. ``loadfile`` returns
  ``nil`` and the error message, as in standard Lua.

Language
********

* ``global`` is a reserved word of Lua 5.5. The standard configuration still
  permits it as a name, |BRIDLE| does not. The option
  :kconfig:option:`CONFIG_LUA_COMPAT` changes this.
* Lua always uses a point as the decimal separator. There are no locales.

Random numbers
**************

Lua calculates the first seed from an address and the time. On a device, both
can be the same after each restart. Then ``math.random`` gives the same sequence.
If this is a problem, call ``math.randomseed`` with a value from a random source.
