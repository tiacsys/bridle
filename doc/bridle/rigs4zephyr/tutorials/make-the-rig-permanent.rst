.. _rigs4zephyr_tutorials_make-the-rig-permanent:

Making the rig permanent
==========================

.. admonition:: Prerequisites

   - :ref:`rigs4zephyr_tutorials_write-a-shield-template` — the module.
   - :ref:`rigs4zephyr_tutorials_give-a-board-a-socket` — the board.
   - :ref:`rigs4zephyr_tutorials_build-a-rig-on-the-fly` is worth reading first for context, but
     is not required: this tutorial writes by hand what that one generates.

.. note::

   This tutorial's board and rig names come from btr-shields, the
   harness repository the rig model comes from, not from bridle's own
   corpus — see :ref:`rigs4zephyr_tutorials_build-a-rig-that-exists`'s own note. Read it for
   the mechanism; bridle's own boards and shields are ``seeeduino_lotus``
   and ``grove_btn``/``grove_led``, as used there.

The shortcut got the LED blinking. It cannot do anything else: it places
exactly one module, in the one obvious socket, with no settings. The moment
Rae wants a second module — or a name they can put in CI, or a review
comment on a wiring change — the rig has to exist as a file.

**One new concept: a rig is two files, and the split between them is the
point.**

Write the two files
---------------------

.. code-block:: console

   $ mkdir -p acme-rigs/boards/rigs/acme_bench

.. code-block:: yaml

   # acme-rigs/boards/rigs/acme_bench/rig.yml
   rig:
     name: acme_bench

.. code-block:: yaml

   # acme-rigs/boards/rigs/acme_bench/acme_bench.yml
   instances:
     - name: status
       shield: acme_grove_led
       socket: grove_d2

Build it by name:

.. code-block:: console

   $ west build -b nucleo_f411re/stm32f411xe/rig \
       btr-shields/samples/rigs/scenario-1 -- -DRIG=acme_bench

.. note::

   If you followed :ref:`rigs4zephyr_tutorials_build-a-rig-on-the-fly`, you can generate exactly
   this pair instead of typing it, and then edit it:

   .. code-block:: console

      $ west rigs --explain acme_grove_led

   Promotion is a copy-paste away from a checked-in rig on purpose — the
   quick path feeds the durable one rather than competing with it.

Why two files
---------------

``rig.yml`` is the :term:`rig metadata file`. It answers *which rig is
this*: the name, and the revision/variant axes it declares. It contains
no hardware description whatsoever — not even a board.

``acme_bench.yml`` is the :term:`rig content file`. It answers *what is
assembled*: instances, and later wires and parameters.

The reason they are separate is that they answer questions at different
times. The build system must know which rig you named, and where its
files are, **before** it can read any hardware description — that is how
``-DRIG=acme_bench`` turns into a directory. Content that cannot be read
that early has no business being in the file that is.

Neither file names a board, and that is the second half of the split. Which
board it is today is the invocation's answer — the same ``-b`` you already
passed above:

.. code-block:: console

   $ west build -b nucleo_f411re/stm32f411xe/rig \
       btr-shields/samples/rigs/scenario-1 -- -DRIG=acme_bench

One detail of the board is left in the content file, though: ``grove_d2`` is
the name this board gave to its socket. Another board may call it something
else.

Make it fit other boards
--------------------------

What you mean is *a Grove socket*. Say so, and give it a name of your own:

.. code-block:: yaml

   # acme-rigs/boards/rigs/acme_bench/acme_bench.yml
   sockets:
     - name: status_socket
       type: grove
   instances:
     - name: status
       shield: acme_grove_led
       socket: status_socket

On a board with a single Grove socket, this is all. For a board with several,
add a small file that says which one it is:

.. code-block:: yaml

   # acme-rigs/boards/rigs/acme_bench/boards/seeeduino_lotus.yml
   sockets:
     status_socket: grove_d2

Now the rig builds on both kinds of boards, and the list of modules does not
have to change for either. To try another socket without editing a file, name it
in the command:

.. code-block:: console

   $ west build -b seeeduino_lotus \
       btr-shields/samples/rigs/scenario-1 -- -DRIG=acme_bench:status_socket=grove_d4

:ref:`rigs4zephyr_reference_rig-file_sockets` has all the rules.

Three things you could not have before
----------------------------------------

**A name.** ``acme_bench`` is now a thing CI can build, a colleague can
review, and ``west rigs`` can list. Check:

.. code-block:: console

   $ west rigs
   acme_bench
   ard_datalogger
   ...

**A named instance.** The shortcut had to call the instance after the
shield; you called it ``status``. That name is not decoration — it appears
in the :term:`config sheet`, and it is how a second instance of the same
module stays distinguishable from the first.

**Room to grow.** ``instances:`` is a list. Add a second entry and you have
two modules; that is the whole change, and it is what the next tutorial
does.

Read the sheet again
----------------------

.. code-block:: console

   $ cat build/rig/config-sheet.md

.. code-block:: text

   # Physical configuration sheet — rig `acme_bench`

   Board: **nucleo_f411re/stm32f411xe/rig**

   ## Socket assignment

   | instance | shield | socket |
   |---|---|---|
   | status | acme_grove_led | grove_d2 |

One row now. It is the same document that told Rae which Arduino pin the
data logger's chip-select landed on in :ref:`rigs4zephyr_tutorials_build-a-rig-that-exists`, and
it grows a row per module — which is exactly what you want in your hand
when you are the one plugging the connectors in.

Next
------

:ref:`rigs4zephyr_tutorials_add-a-second-socket` puts a second Grove connector on the board and a
second module in the rig — and makes the socket inference you relied on
earlier start refusing to guess.
