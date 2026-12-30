.. _rpc_messages:

Messages of the RPC service
###########################

This page is for authors of a client. A client needs only this page and a library for `CBOR`_.
The file :bridle_file:`subsys/rpc/rpc.cddl` describes all messages in the language `CDDL`_. It
is the contract between the device and all clients.

.. contents::
   :local:
   :depth: 1

A first session
***************

Each message is a list. The first number is the kind of the message. These are messages of one
session in the notation of CBOR, ``>`` is to the device and ``<`` is from the device:

.. literalinclude:: ../../../tests/subsys/rpc/session.txt
   :language: none
   :start-at: > [0

The sample :ref:`rpc-sample` has a small client in Python. The file
:bridle_file:`tests/subsys/rpc/messages.txt` has an example of each message as bytes. Use
it for the tests of your client.

What a client must do
*********************

These rules are a part of the schema:

.. literalinclude:: ../../../subsys/rpc/rpc.cddl
   :language: none
   :start-at: ; Messages of the RPC service
   :end-before: message = to_device

Schema
******

.. literalinclude:: ../../../subsys/rpc/rpc.cddl
   :language: none
   :start-at: message = to_device

.. _`CBOR`: https://www.rfc-editor.org/rfc/rfc8949
.. _`CDDL`: https://www.rfc-editor.org/rfc/rfc8610
