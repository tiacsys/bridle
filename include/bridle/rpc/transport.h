/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief API between the RPC service and its transports
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_RPC_TRANSPORT_H_
#define BRIDLE_INCLUDE_BRIDLE_RPC_TRANSPORT_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Carry the messages of the RPC service
 * @defgroup rpc_transport Transports
 * @ingroup rpc
 *
 * A transport moves complete messages between the client and the service, for example over TCP, a
 * serial line or RPMsg. The service does not know its transports, and a transport does not look
 * into the messages.
 *
 * A link is one connection to a client. A transport with connections needs at least two links: the
 * service refuses a second client with a message, and a client that comes back can be faster than
 * the end of its old connection. A serial line is one link that always exists.
 *
 * What a transport must do:
 * - Give only complete messages to the service. If a message is damaged, a serial line drops it.
 *   The client then sends it again.
 * - Close a connection that sends a message longer than @kconfig{CONFIG_RPC_MESSAGE_SIZE}.
 * - Close a connection that sends no complete message in @kconfig{CONFIG_RPC_ALIVE_INTERVAL_MS}
 *   after its start. The service knows a link only after its first message. A client that comes
 *   back needs a free link before its session ends, thus this limit must not be longer.
 * - Receive in a thread with a higher priority than @kconfig{CONFIG_RPC_THREAD_PRIORITY}. If other
 *   threads use the CPU for a long time, the service then gets a waiting message before it decides
 *   that the client is lost.
 *
 * The longest message must need clearly less time than @kconfig{CONFIG_RPC_ALIVE_INTERVAL_MS} on
 * the link. Otherwise the client sends the same call again, or it is lost. For example, a message
 * with 1024 bytes needs 90 ms on a serial line with 115200 baud, and 1 s with 9600 baud.
 *
 * A transport with small buffers must split the messages, and put them together again. For example,
 * the buffers of RPMsg usually have 512 bytes.
 * @{
 */

struct rpc_link;

/**
 * @brief Functions of a transport
 *
 * The service calls them in its own thread, one at a time. While it does this, the transport can be
 * in rpc_link_receive(). Thus, these functions must not wait for the thread that receives.
 */
struct rpc_transport {
	/**
	 * Send one message. The function can wait, but only for a limited time that is shorter than
	 * @kconfig{CONFIG_RPC_ALIVE_INTERVAL_MS}. The message is valid only during the call.
	 *
	 * Return 0, or a negative error code if the link is broken. The service then calls
	 * rpc_transport::close. The session continues, and the client can come back on another
	 * link.
	 */
	int (*send)(struct rpc_link *link, const uint8_t *message, size_t size);
	/**
	 * The service does not use this link any more. A transport with connections closes the
	 * connection after the data that it already sent. A serial line does nothing. The next
	 * message on this link starts from the beginning.
	 *
	 * The service can call both functions again for the same link, until rpc_link_closed()
	 * returns. For example, it calls this function two times for one message if the answer to a
	 * goodbye cannot be sent. After the first time, rpc_transport::send returns an error, and
	 * this function does nothing.
	 */
	void (*close)(struct rpc_link *link);
};

/** @brief A connection. It is usually a part of a larger structure of the transport. */
struct rpc_link {
	/** Functions of the transport */
	const struct rpc_transport *transport;
};

/**
 * @brief Give a message from the client to the service
 *
 * The function returns after the service did all work for this message and sent the answer. Thus,
 * the transport needs no queue, and a fast client must wait. Several links can call the function at
 * the same time. It must not run in an interrupt or in a function of struct rpc_transport.
 *
 * @param link The link. A new one needs no other call before this.
 * @param message The message. The service changes the buffer, so that it needs no copy.
 * @param size Number of bytes, up to @kconfig{CONFIG_RPC_MESSAGE_SIZE}
 *
 * @retval 0 The transport can give the next message.
 * @retval -ENOTCONN The service closed this link during the call. Do not read from the connection
 *                   any more.
 */
int rpc_link_receive(struct rpc_link *link, uint8_t *message, size_t size);

/**
 * @brief Tell the service that a connection is closed
 *
 * After this function, the service does not use the link, and the transport can use its memory
 * again. The function waits until a running rpc_transport::send returned. Call it for each link
 * that gave a message to the service, also after rpc_transport::close.
 *
 * The session of the client continues until its time ends. It must not run in an interrupt or in a
 * function of struct rpc_transport.
 *
 * @param link The link
 */
void rpc_link_closed(struct rpc_link *link);

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_RPC_TRANSPORT_H_ */
