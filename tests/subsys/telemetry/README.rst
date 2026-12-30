.. _tests-subsys-telemetry:

Telemetry Service Testing
#########################

These tests report data and read the messages. They cover:

* the hello message with the channels and the last states
* the start of a new block after a gap
* all types of values and texts that are not UTF-8
* eight channels with 10, 50 and 100 Hz, and events, from interrupts
* a reader that hangs, and the number of lost samples and events
* two readers, a close at any time, and a reader thread that is aborted
* changes of states during many events
* states that do not fit into the hello message
* polled groups: the common time grid, no calls without a reader, a late work
  queue, and a reader that closes and opens fast

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/subsys/telemetry

The tool zcbor made the decoder in :file:`src/decoder` from the schema
:bridle_file:`subsys/telemetry/telemetry.cddl`. Thus each message in the tests is
compared with the schema. If you change the schema, make the decoder again:

.. code-block:: console

   $ python3 -m pip install 'cbor2<6' jinja2 pyyaml regex
   $ cd bridle/tests/subsys/telemetry/src/decoder
   $ python3 ../../../../../../modules/lib/zcbor/zcbor/zcbor.py code --decode \
          --cddl ../../../../../subsys/telemetry/telemetry.cddl \
          --entry-types message --default-max-qty 8 --default-bit-size 64 \
          --output-c telemetry_decode.c --output-h telemetry_decode.h \
          --output-h-types telemetry_decode_types.h --file-header "$(cat header.txt)"
   $ clang-format -i telemetry_decode*
