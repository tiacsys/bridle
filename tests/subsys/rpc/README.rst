.. _tests-subsys-rpc:

RPC Service Testing
###################

A small client in these tests sends messages to the service and reads the answers. Its
transport only copies the messages. The tests cover:

* the start and the end of a session, a second client, and a client of another protocol
* a client that is lost, that comes back in time, and that says goodbye, also during a
  slow method
* a call that the client sends again because the answer is lost
* the limits of all types, wrong names, wrong values and damaged messages
* many random messages, and random actions of two clients: each session has exactly one end,
  and each call runs exactly once
* the description of the methods and its checksum
* claims: before and during a session, two at the same time, and during a method

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/subsys/rpc

The file :file:`messages.txt` has an example of each message, for these tests and for
programs on a PC. The script :file:`messages.py` makes it, and compares each message with
the schema :bridle_file:`subsys/rpc/rpc.cddl`. The tool zcbor made the decoder in
:file:`src/decoder` from the same schema. If you change the schema or the groups in
:file:`src/services.c`, make both again:

.. code-block:: console

   $ python3 -m pip install 'cbor2<6' jinja2 pyyaml regex
   $ cd bridle/tests/subsys/rpc
   $ python3 messages.py --zcbor ../../../../modules/lib/zcbor
   $ cd src/decoder
   $ python3 ../../../../../../modules/lib/zcbor/zcbor/zcbor.py code --decode \
          --cddl ../../../../../subsys/rpc/rpc.cddl \
          --entry-types from_device item --default-max-qty 8 --default-bit-size 64 \
          --output-c rpc_decode.c --output-h rpc_decode.h \
          --output-h-types rpc_decode_types.h --file-header "$(cat header.txt)"
   $ clang-format -i rpc_decode*
