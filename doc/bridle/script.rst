.. _script:

Script engine
#############

A script changes what a device does without a new firmware. The script engine of
|BRIDLE| runs scripts in the language `Lua`_ 5.5. You start and end a script from
the shell or from C code. A script calls the services of your application, and a
bad script cannot stop the firmware.

.. warning::

   The script engine is experimental. Its API and its commands can change in the
   next version.

Start with the tutorial :ref:`script_tutorial_first_script`. You can also use Lua
without the engine, see :ref:`script_howto_lua_library`.

.. toctree::
   :maxdepth: 2
   :caption: Tutorials

   script/tutorials/index

.. toctree::
   :maxdepth: 2
   :caption: How-to guides

   script/howto/index

.. toctree::
   :maxdepth: 2
   :caption: Reference

   script/reference/index

.. toctree::
   :maxdepth: 2
   :caption: Explanation

   script/explanation/index

.. _`Lua`: https://www.lua.org/manual/5.5/
