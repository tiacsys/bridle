.. _tests-modules-lua:

Lua Library Testing
###################

These tests use Lua without the script engine. They cover:

* numbers with 32 bits, with 64 bits, and with mixed widths
* texts that are a number, and texts that only look like one
* each standard library, and the selection of libraries by the application
* scripts as text and as bytecode, with and without the parser
* errors: syntax, runtime, full memory, and access to files
* many long texts in a small heap
* the end of a long library function and of a coroutine, and the limit for the use of the stack

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/modules/lua
