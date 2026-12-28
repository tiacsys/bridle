.. _lua-hello-sample:

Hello Lua
#########

Call a Lua function from C, and a C function from Lua.

Overview
********

The firmware contains the script :file:`hello.lua`:

.. literalinclude:: src/hello.lua
   :language: lua
   :start-at: print(

The program in :file:`main.c` does these steps:

#. It gives Lua a heap of 32 KB.
#. It makes the C function ``board()`` available to the script.
#. It loads the script and calls the Lua function ``greet()``.
#. It prints the result and the highest memory use of Lua.

For a description of each step, see :ref:`script_howto_lua_library`.

Requirements
************

The sample needs approximately 122 KB of flash and 42 KB of RAM on
|zephyr:board:mps2|. It uses no peripherals except the console.

The automatic tests use the following platforms (located
in :bridle_file:`samples/lua/hello/tests.yaml`):

.. table-from-tests-yaml::

Building and Running
********************

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/lua/hello
     :build-dir: lua-hello-native_sim
     :board: native_sim
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Press :kbd:`CTRL+C` to stop the program.

* As emulation of |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/lua/hello
     :build-dir: lua-hello-mps2
     :board: mps2/an385
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Exit QEMU by pressing :kbd:`CTRL+A` :kbd:`x`.

Sample Output
=============

On |zephyr:board:mps2|:

.. code-block:: console

   hello.lua is loaded
   Hello Zephyr, this is Lua 5.5 on mps2/an385
   Lua used at most 9716 bytes

Next Steps
**********

Add an error to :file:`hello.lua`, for example the line ``local x = (``. Build
and run the sample again. The program shows the error of Lua:

.. code-block:: console

   Lua error: hello.lua:11: unexpected symbol near <eof>
