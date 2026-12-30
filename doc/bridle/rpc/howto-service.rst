.. _rpc_howto_service:

Offer the functions of a service
################################

This page connects a heater to the :ref:`rpc`. The heater is a service with a normal C API. It
does not need to know the RPC: put the connection into one small file.

Add an option and a file
************************

Add a Kconfig option, and build the file only with this option:

.. code-block:: kconfig

   config HEATER_RPC
           bool "Control the heater over the RPC"
           default y
           depends on RPC

.. code-block:: cmake

   target_sources_ifdef(CONFIG_HEATER_RPC app PRIVATE src/heater_rpc.c)

Define the group
****************

.. code-block:: c

   #include <bridle/rpc/rpc.h>

   RPC_GROUP_DEFINE(heater, "Keeps the block at a temperature");

The name must be unique in the firmware. The client shows the second text to a person.

Write a method
**************

The parameters of a method are a structure, and so is its result:

.. code-block:: c

   struct target {
           float target;
   };

   static struct rpc_limits target_limits(void)
   {
           return (struct rpc_limits){heater_min_target() / 1000.0, heater_max_target() / 1000.0};
   }

   static int set(struct rpc_call *call, const struct target *params, struct rpc_none *result)
   {
           int rc = heater_set(lroundf(params->target * 1000));

           if (rc == -EIO) {
                   return rpc_fail(call, RPC_ERROR_FAILED, NULL, "The heater has a fault");
           }
           return rc;
   }

   RPC_METHOD_DEFINE(heater, set, RPC_CONTROLS, "Set the target and switch the heater on", set,
                     RPC_PARAMS(struct target,
                                RPC_PARAM(target, "°C", RPC_LIMITS_FROM(target_limits),
                                          RPC_REQUIRED, "Temperature to hold")),
                     RPC_NO_RESULT);

* Describe all members of the structure, in their order. The type of a member selects the type
  in the messages.
* The limits are a part of the description. Use :c:macro:`RPC_LIMITS` for numbers that you know
  in the build, and :c:macro:`RPC_LIMITS_FROM` if they depend on the hardware.
* If the client can leave out a parameter, give it a default value with
  :c:macro:`RPC_DEFAULT` instead of :c:macro:`RPC_REQUIRED`.
* The method can return a negative error code. The client gets a code of the RPC for it, but the
  text is only a number. With :c:func:`rpc_fail`, you give a text that helps a person.
* The function must not wait.

Select the access of the method carefully, see :ref:`rpc_claims`. Use ``RPC_READS`` if it changes
nothing, and else ``RPC_CONTROLS``. Use ``RPC_ALWAYS`` only for a method that must work during a
script too, for example to stop it.

Return a result
***************

.. code-block:: c

   struct state {
           float temperature;
           float target;
           bool reached;
   };

   static int state(struct rpc_call *call, const struct rpc_none *params, struct state *result)
   {
           struct heater_state state;

           heater_get(&state);
           result->temperature = state.temperature_mc / 1000.0f;
           /* There is no target if the heater is off. */
           result->target = state.on ? state.target_mc / 1000.0f : NAN;
           result->reached = state.reached;
           return 0;
   }

   RPC_METHOD_DEFINE(heater, state, RPC_READS, "Read the state", state, RPC_NO_PARAMS,
                     RPC_RESULT(struct state,
                                RPC_FIELD(temperature, "°C", "Measured temperature"),
                                RPC_FIELD(target, "°C", "Target, or no value"),
                                RPC_FIELD(reached, "", "The block has the target temperature")));

A text that is ``NULL`` and a float that is not a number become "no value". A text in a result
must not be on the stack of the method. Use an array in the structure for a text that the method
makes.

Go to a safe state without a client
***********************************

If the PC is gone, nobody watches the heater. Switch it off at the end of the session:

.. code-block:: c

   static void client_gone(enum rpc_end end)
   {
           if (!rpc_claim_blocks(RPC_GROUP(heater))) {
                   heater_off();
           }
   }

   RPC_LISTENER_DEFINE(heater_client_gone, client_gone);

The function runs once for each session: after a goodbye, or when the client is lost. A short
break of the connection does not call it.

The question about the claim is important: if a script runs, the script controls the heater, and
it does not need the PC. The order is always clear, because a claim never starts while this
function runs. A script that takes its claim at the same time waits, and then finds the heater
off.

Protect a longer action
***********************

A service that needs the device for itself takes a claim:

.. code-block:: c

   RPC_CLAIM_DEFINE(script_claim, script);

   rpc_claim_take(&script_claim, "script %s, run %u", name, run);
   /* Now, no method with RPC_CONTROLS runs, except those of the group script. */
   rpc_claim_release(&script_claim);

:c:func:`rpc_claim_take` waits for a method that runs. Do not call it while you hold a mutex that
a method needs. If a method itself starts the action, it must take the claim before it returns.

Check the result
****************

The build finds many faults: a type that is not possible, a default outside of the limits, a
member without a description, or a method with the parameters of another one.

The service finds the others when it starts. Look for errors of the module ``rpc`` in the log:

.. code-block:: none

   <err> rpc: heater.set: the default of target is wrong
   <err> rpc: The description of heater.state is longer than a message

If a function for the limits gives wrong values, or if the texts are too long, correct them. For
long descriptions, you can also increase :kconfig:option:`CONFIG_RPC_MESSAGE_SIZE`.
