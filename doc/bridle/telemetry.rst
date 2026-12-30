.. _telemetry:

Telemetry service
#################

The telemetry service publishes what happens in a device: measured values, events and
states, all on one timebase. Each service of a device reports its own data. A reader
takes the data as compact messages and sends them, for example to a PC.

.. warning::

   The telemetry service is experimental. Its API and its messages can change in the
   next version.

The sample :ref:`telemetry-sample` shows eight channels and some events. Enable the
service with :kconfig:option:`CONFIG_TELEMETRY`.

To see the data in a browser, continue with the live view:

.. toctree::
   :maxdepth: 1

   telemetry/live-view

.. contents::
   :local:
   :depth: 1

Report data
***********

All functions in this section can run in an interrupt, but not in a zero-latency
interrupt. They never wait. If there is no reader, the service keeps only the states.

A service that reports data does not need to know the telemetry. Put the
connection into one small file, and add a Kconfig option for this file:

.. code-block:: kconfig

   config ADC_TELEMETRY
           bool "Report the values of the ADC"
           default y
           depends on TELEMETRY

Build the file only with this option, because the header needs
:kconfig:option:`CONFIG_TELEMETRY`:

.. code-block:: cmake

   target_sources_ifdef(CONFIG_ADC_TELEMETRY app PRIVATE src/adc_telemetry.c)

The groups and the states are global C symbols. Thus start their names with the name of
your service.

Samples
=======

Channels that you sample together are a group. Define a group in a C file:

.. code-block:: c

   #include <bridle/telemetry/telemetry.h>

   #define PERIOD_US 10000

   TELEMETRY_GROUP_DEFINE(adc_group, "adc", TELEMETRY_I16, PERIOD_US,
                          TELEMETRY_CHANNEL("detector", "V", 3.3f / 4096, 0.0f),
                          TELEMETRY_CHANNEL("pressure", "bar", 0.001f, -1.0f));

This group has raw values with 16 bits, and one sample each 10000 microseconds. The
reader calculates each value: raw value * scale + offset. Use the smallest type that
fits.

Report each sample with the time of the measurement:

.. code-block:: c

   static void sample(struct k_timer *timer)
   {
           int16_t raw[] = {read_detector(), read_pressure()};

           telemetry_samples(&adc_group, telemetry_now(), raw, 1);
   }

   static K_TIMER_DEFINE(timer, sample, NULL);

   /* In the start function of the service: */
   k_timer_start(&timer, K_USEC(PERIOD_US), K_USEC(PERIOD_US));

You can also report many samples with one call, for example from a DMA buffer. Then the
time is the time of the first sample.

The service puts the samples of a group into a block with the time of the first sample.
If a sample is late, early or missing, a new block starts. Thus a gap stays visible. The
limit is :kconfig:option:`CONFIG_TELEMETRY_TOLERANCE_US`.

Use the real period of the source. A timer of the kernel rounds its period up to whole
ticks. For example, a timer with 30 Hz has a period of 34 ms at 1000 ticks in a second,
not 33.3 ms. With the wrong period, the difference becomes larger with each sample. Then a
new block starts after some samples, and the service needs more blocks and messages.

A reader can tell the two cases apart. The expected time of a block is the time of the
block before it, plus its number of samples * period. If the new block is more than half a
period later than expected, samples are missing. If the difference is smaller, the period
is not exact.

Polled groups
=============

Some values have no rate of their own, for example the number of free buffers. For such
a value, define a polled group. The service calls your function when the group is due:

.. code-block:: c

   static int measure(void *values, bool first)
   {
           int32_t *raw = values;

           raw[0] = free_buffers();

           return 0;
   }

   TELEMETRY_POLLED_GROUP_DEFINE(pool_group, "pool", TELEMETRY_I32, 1, measure,
                                 TELEMETRY_CHANNEL("free", "", 1.0f, 0.0f));

This group has one sample each second. The function writes one raw value for each channel.
If it returns a negative error code, there is no sample, and the reader sees a gap.

Polled groups need :kconfig:option:`CONFIG_TELEMETRY_POLL`. Select it in the Kconfig
option of your service. Without it, the service has no code for polled groups, and the
macro stops the build.

.. code-block:: kconfig

   config POOL_TELEMETRY
           bool "Report the free buffers of the pool"
           depends on TELEMETRY && TIMEOUT_64BIT
           select TELEMETRY_POLL

The service calls the functions only while there is a reader. ``first`` is true at the
first call for a reader. Use it if the function needs the values of its last call, for
example for an average.

The time grid
-------------

All polled groups use one time grid:

* The rate of each group divides :kconfig:option:`CONFIG_TELEMETRY_RATE_MAX_HZ` (default
  100 Hz). This highest rate divides 1000000, thus each period is a whole number of
  microseconds. A rate is not higher than
  :kconfig:option:`CONFIG_SYS_CLOCK_TICKS_PER_SEC`. Else the build stops.
* The samples are at whole multiples of the period since the start of the device. Groups
  that are due at the same time get the same time. A reader gets the first sample at the
  first of these times after it opened.
* No timer runs at the highest rate. The service wakes up only when a group is due.

The function runs at the first tick of the kernel that is not before the time of the
sample. Thus it can be up to one tick late.

The work queue
--------------

The functions run in the system work queue. Each function must be short and must not wait.
All other work of this queue waits for it, and a long function adds jitter to the other
work.

The queue can also be late because of other work. Then a group gets one sample for the
last of its times that passed, and the earlier times are a gap. There are no two samples
with the same time, and the service does not call a function several times to catch up.
The value of such a sample is newer than its time.

.. _telemetry_metrics:

CPU load and memory
===================

The service and the script engine have two polled groups for this. Both are off by
default:

.. list-table::
   :header-rows: 1

   * - Option
     - Group
     - Channels
   * - :kconfig:option:`CONFIG_TELEMETRY_KERNEL`
     - ``kernel``
     - ``cpu load`` in %, ``heap used`` and ``heap peak`` in bytes
   * - :kconfig:option:`CONFIG_SCRIPT_TELEMETRY_MEMORY`
     - ``script``
     - ``heap used`` and ``heap peak`` in bytes

Each group has one sample each second. Change the rate with
:kconfig:option:`CONFIG_TELEMETRY_KERNEL_RATE_HZ` or
:kconfig:option:`CONFIG_SCRIPT_TELEMETRY_MEMORY_RATE_HZ`. The same rules apply as for all
polled groups.

``kernel``
----------

The CPU load is the average since the sample before. It is the part of the time in which
the CPU did not run an idle thread. The first sample of this group comes one to two
periods after a reader opened: the average starts at the first time of the group, and its
first value is one period later.

:kconfig:option:`CONFIG_TELEMETRY_KERNEL` switches on the thread statistics of the
scheduler. The kernel then does some work at each context switch, also without a reader.
The option is not available with more than one CPU (SMP): there, the counters of the
kernel can fall, and the load would be wrong.

* The values come from the thread statistics of the scheduler. The service does not use
  :c:func:`cpu_load_get`, thus other users of that function do not change the values, and
  the service does not change theirs.
* The scheduler has no own counter for the time in interrupts. An interrupt that comes in
  an idle thread can count as idle time.
* On :zephyr:board:`native_sim`, C code takes no time: the simulated time continues only
  while the CPU waits, or in :c:func:`k_busy_wait`, which counts as load. Thus a
  calculation in C code gives a load of 0 %. A long calculation in a script does count,
  because the script engine calls :c:func:`k_busy_wait` while the script runs. These
  values are not the ones of a device. For real values, use hardware or an emulation, for
  example :zephyr:board:`mps2`.

The heap channels are the system heap of :c:func:`k_malloc`. They exist only if the
firmware has this heap, see :kconfig:option:`CONFIG_HEAP_MEM_POOL_SIZE`. The peak is the
highest use since the start of the device.

``script``
----------

The values are the ones of :c:func:`script_heap_get`: the running script, or the last one.
The peak is the highest use since the start of this script. The used bytes include the
memory that the engine keeps free for ``teardown()``, and memory that Lua did not collect
yet. After the end of a script, the used bytes fall.

Events
======

An event has a time, a source, a kind and a value:

.. code-block:: c

   telemetry_event(telemetry_now(), "measure", "fluid", telemetry_boolean(true));

The value is a text, an integer, a floating-point number, true or false, or null. The
service copies all texts. It shortens texts that are too long, see
:kconfig:option:`CONFIG_TELEMETRY_TEXT_SIZE`.

States
======

A state keeps its last value, thus a new reader knows it at once:

.. code-block:: c

   TELEMETRY_STATE_DEFINE(heater_state, "heater", "state");

   telemetry_state_set(&heater_state, telemetry_now(), telemetry_text("heating"));

Each change of the value is also an event. If you set the same value again, nothing
happens.

Time
====

All times are the time since the start of the device in microseconds, with 64 bits.
The precision is one tick of the kernel. On :zephyr:board:`native_sim` one tick is
10 ms if you do not change it. For a precision of 1 ms, set
:kconfig:option:`CONFIG_SYS_CLOCK_TICKS_PER_SEC` to 1000 or more.

Read the messages
*****************

There is one reader at a time. It gets one complete message with each call:

.. literalinclude:: ../../samples/telemetry/src/console.c
   :language: c
   :dedent:
   :start-at: size = telemetry_open
   :end-at: telemetry_close

:c:func:`telemetry_read` waits for the next message. If the connection to the PC ends,
another thread can call :c:func:`telemetry_close`. Then the wait ends.

.. caution::

   Do not abort a thread that is in :c:func:`telemetry_read`. If it happens, call
   :c:func:`telemetry_close` before you use the object of this thread again. Then a new
   reader can start.

If data is lost
***************

A slow reader never delays a source. If the buffers are full, the service drops new data
and counts it. Then the reader gets a message with the time and the number of the lost
samples or events. If the change of a state is lost, the reader gets the last value
later.

Some states can be too many for the first message. Each of them then follows as an event.
If such a state changes before its event is sent, only the last value arrives, and the
service does not count this as a loss.

The buffer for samples has :kconfig:option:`CONFIG_TELEMETRY_BLOCK_COUNT` blocks with
:kconfig:option:`CONFIG_TELEMETRY_BLOCK_SIZE` bytes each. With the default values, the
eight channels of the sample fill it in approximately 7 s. The buffer for events has
:kconfig:option:`CONFIG_TELEMETRY_EVENT_BUFFER_SIZE` bytes. Events can fill one half of
it. The last quarter is only for the changes of states. Thus many events do not push them
out.

A source can report an event with :c:func:`telemetry_event_rare`. Such an event can also
use the third quarter of the buffer. So the events of :c:func:`telemetry_event` do not
push it out. Use it only for a few events that come seldom and that a reader must not
miss, for example the values at the start of a run. Do not use it for an event that can
come all the time: then it fills its part, and the other rare events get lost.

On :zephyr:board:`mps2`, the service needs approximately 5 KB of flash and 14 KB of RAM
with the default values. The library zcbor needs flash too. The buffer of the reader
needs :kconfig:option:`CONFIG_TELEMETRY_MESSAGE_SIZE` bytes.

The service locks the interrupts while it copies data. The time does not depend on the
reader. It becomes longer with larger blocks, longer texts, and more groups and states.

Messages
********

The messages are in `CBOR`_. The first message of a reader is always ``hello``. It
describes all groups, channels and states. A recording is all messages one after the
other.

The key ``boot`` in ``hello`` is a number that is different at each start of the device,
see :c:func:`boot_number_get`. The numbers of script runs begin again after a reset.
Together with ``boot``, they are unique. A device without an entropy driver can have the
same number again.

All groups must fit into ``hello``. States that do not fit follow directly after it as
events. At the start, the service calculates the size for the longest texts. If
:kconfig:option:`CONFIG_TELEMETRY_MESSAGE_SIZE` is smaller, the log shows the size that
you need.

Within one group, the messages are in the order of their times, if the source reports the
samples in this order. The events are in the order of the calls. An interrupt can come
between :c:func:`telemetry_now` and :c:func:`telemetry_event`. Then an event with a later
time comes first. Thus a reader must sort the events by their times.

.. hint::

   After 71 minutes, a time needs more than 32 bits. Make sure that your decoder on the
   PC supports this.

This schema in `CDDL`_ describes the messages:

.. literalinclude:: ../../subsys/telemetry/telemetry.cddl
   :language: none
   :start-at: message =

The service has no login and no encryption. The transport must protect the data if this
is necessary.

C API
*****

.. doxygengroup:: telemetry
   :project: bridle

.. _`CBOR`: https://www.rfc-editor.org/rfc/rfc8949
.. _`CDDL`: https://www.rfc-editor.org/rfc/rfc8610
