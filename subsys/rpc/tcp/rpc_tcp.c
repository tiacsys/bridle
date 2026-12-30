/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One thread accepts the connections and receives all messages. It also closes the sockets, so that
 * no other thread uses a closed one. The thread of the service sends the answers.
 *
 * While the service handles a message, this thread waits. A client that comes back at this time
 * waits in the queue of the listening socket.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

#include <bridle/rpc/transport.h>

LOG_MODULE_DECLARE(rpc, CONFIG_RPC_LOG_LEVEL);

BUILD_ASSERT(CONFIG_RPC_TCP_THREAD_PRIORITY < CONFIG_RPC_THREAD_PRIORITY,
	     "The service must not run before the thread that receives");
/* See read_part(). */
BUILD_ASSERT(CONFIG_RPC_MESSAGE_SIZE <= UINT16_MAX, "A web page could call a method");
BUILD_ASSERT(CONFIG_ZVFS_POLL_MAX >= CONFIG_RPC_TCP_CONNECTIONS + 1,
	     "CONFIG_ZVFS_POLL_MAX is too small for the connections");

/* The length in front of each message */
#define HEAD_SIZE sizeof(uint32_t)

/* A client that does not read must not stop the service for longer than this. */
#define SEND_MS (CONFIG_RPC_ALIVE_INTERVAL_MS / 2)

/* How long the thread sleeps before it looks for links that the service closed */
#define CHECK_MS MAX(CONFIG_RPC_ALIVE_INTERVAL_MS / 10, 1)

/*
 * The connections that can wait while a method runs. A client that gets no answer connects again
 * and again. Only sockets of the PC use this number.
 */
#define WAITING_CONNECTIONS 8

/* How long to wait if the network is not ready, or if there is no memory */
#define RETRY_MS 1000

struct connection {
	struct rpc_link link;
	/* -1 if there is no connection */
	int sock;
	/* Set by the service: this thread closes the socket. */
	atomic_t closed;
	/* The connection must send a complete message before this uptime in milliseconds. */
	int64_t deadline;
	/* The client sent a complete message. */
	bool started;
	/* Bytes of the head and of the message that are here */
	size_t received;
	uint8_t head[HEAD_SIZE];
	uint8_t message[CONFIG_RPC_MESSAGE_SIZE];
};

static struct connection connections[CONFIG_RPC_TCP_CONNECTIONS];

/* ---- For the service, in its thread ---- */

/* Return true if it can work later. */
static bool is_temporary(int error)
{
	return error == EAGAIN || error == EWOULDBLOCK || error == ENOBUFS || error == ENOMEM;
}

static int send_message(struct rpc_link *link, const uint8_t *message, size_t size)
{
	struct connection *connection = CONTAINER_OF(link, struct connection, link);
	int64_t deadline = k_uptime_get() + SEND_MS;
	uint8_t head[HEAD_SIZE];
	struct net_iovec parts[] = {
		{.iov_base = head, .iov_len = sizeof(head)},
		{.iov_base = (void *)message, .iov_len = size},
	};
	struct net_msghdr content = {.msg_iov = parts, .msg_iovlen = ARRAY_SIZE(parts)};
	ssize_t sent;

	if (atomic_get(&connection->closed)) {
		return -ENOTCONN;
	}

	sys_put_be32(size, head);
	while (content.msg_iovlen > 0) {
		/*
		 * Sockets of the PC do not support a time limit in each case, and another thread
		 * can wait for the same socket. So try again until it works.
		 */
		sent = zsock_sendmsg(connection->sock, &content, ZSOCK_MSG_DONTWAIT);
		if (sent < 0) {
			if (!is_temporary(errno)) {
				return -errno;
			}
			if (k_uptime_get() >= deadline) {
				LOG_WRN("The client does not read");
				return -ETIMEDOUT;
			}
			k_msleep(1);
			continue;
		}
		while (content.msg_iovlen > 0 && sent >= content.msg_iov->iov_len) {
			sent -= content.msg_iov->iov_len;
			content.msg_iov++;
			content.msg_iovlen--;
		}
		if (content.msg_iovlen > 0) {
			content.msg_iov->iov_base = (uint8_t *)content.msg_iov->iov_base + sent;
			content.msg_iov->iov_len -= sent;
		}
	}

	return 0;
}

static void close_link(struct rpc_link *link)
{
	struct connection *connection = CONTAINER_OF(link, struct connection, link);

	(void)atomic_set(&connection->closed, 1);
}

static const struct rpc_transport transport = {
	.send = send_message,
	.close = close_link,
};

/* ---- Receive ---- */

/* From here on, the service does not use the connection. */
static void close_connection(struct connection *connection)
{
	if (connection->started) {
		rpc_link_closed(&connection->link);
	}
	/*
	 * If there is something to read, some systems drop the last answer when they close the
	 * socket.
	 */
	for (int i = 0; i < 16; i++) {
		if (zsock_recv(connection->sock, connection->message, sizeof(connection->message),
			       ZSOCK_MSG_DONTWAIT) <= 0) {
			break;
		}
	}
	(void)zsock_close(connection->sock);
	connection->sock = -1;
}

/*
 * Read a part of the message, but nothing of the next one. Return 1 if the message is complete, 0
 * if not, or a negative error code if the connection must be closed.
 */
static int read_part(struct connection *connection)
{
	size_t received = connection->received;
	uint8_t *at;
	uint32_t size;
	size_t want;
	ssize_t got;

	if (received < HEAD_SIZE) {
		at = &connection->head[received];
		want = HEAD_SIZE - received;
	} else {
		received -= HEAD_SIZE;
		at = &connection->message[received];
		want = sys_get_be32(connection->head) - received;
	}
	got = zsock_recv(connection->sock, at, want, ZSOCK_MSG_DONTWAIT);
	if (got == 0) {
		return -ENOTCONN;
	}
	if (got < 0) {
		return is_temporary(errno) ? 0 : -errno;
	}

	connection->received += got;
	if (connection->received < HEAD_SIZE) {
		return 0;
	}
	/*
	 * This check also keeps web pages away. A browser can send any content to this port, but it
	 * always starts with HTTP or TLS. For example, "POST" or "GET " are much too large as a
	 * length, and so is the start of TLS (0x160301..). The connection ends here, before the
	 * content of the page comes.
	 */
	size = sys_get_be32(connection->head);
	if (size == 0 || size > sizeof(connection->message)) {
		return -EMSGSIZE;
	}

	return connection->received == HEAD_SIZE + size ? 1 : 0;
}

/* Read up to the end of one message, so that all connections get their turn. */
static int receive(struct connection *connection)
{
	size_t before;
	int rc;

	do {
		before = connection->received;
		rc = read_part(connection);
	} while (rc == 0 && connection->received > before);

	if (rc <= 0) {
		return rc;
	}
	connection->received = 0;
	connection->started = true;

	return rpc_link_receive(&connection->link, connection->message,
				sys_get_be32(connection->head));
}

static void accept_connection(int server)
{
	struct connection *connection = NULL;
	int sock = zsock_accept(server, NULL, NULL);
	int on = 1;

	if (sock < 0) {
		LOG_WRN("Cannot accept a connection (%d)", errno);
		/* For example, there is no free socket. */
		k_msleep(CHECK_MS);
		return;
	}
	/* Each message is complete, thus nothing is gained if TCP waits for more. */
	(void)zsock_setsockopt(sock, NET_IPPROTO_TCP, ZSOCK_TCP_NODELAY, &on, sizeof(on));

	ARRAY_FOR_EACH_PTR(connections, other) {
		if (other->sock < 0) {
			connection = other;
			break;
		}
	}
	__ASSERT_NO_MSG(connection != NULL);

	connection->link.transport = &transport;
	connection->sock = sock;
	connection->started = false;
	connection->received = 0;
	connection->deadline = k_uptime_get() + CONFIG_RPC_ALIVE_INTERVAL_MS;
	(void)atomic_clear(&connection->closed);
}

/* Fill the list for poll(). Return how long the thread can wait in milliseconds, or -1. */
static int prepare(struct zsock_pollfd *events, int server)
{
	int wait_ms = -1;
	int used = 0;

	ARRAY_FOR_EACH(connections, i) {
		events[1 + i].fd = connections[i].sock;
		events[1 + i].events = ZSOCK_POLLIN;
		if (connections[i].sock < 0) {
			continue;
		}
		used++;
		if (atomic_get(&connections[i].closed)) {
			wait_ms = 0;
		} else if (wait_ms < 0) {
			wait_ms = CHECK_MS;
		}
	}
	/* Without a free place, new connections wait. */
	events[0].fd = used < ARRAY_SIZE(connections) ? server : -1;
	events[0].events = ZSOCK_POLLIN;

	return wait_ms;
}

static void serve(int server)
{
	struct zsock_pollfd events[1 + ARRAY_SIZE(connections)];
	struct connection *connection;
	bool late;
	int wait_ms;
	int rc;

	while (true) {
		wait_ms = prepare(events, server);
		rc = zsock_poll(events, ARRAY_SIZE(events), wait_ms);
		if (rc < 0) {
			LOG_ERR("Cannot wait for the sockets (%d)", errno);
			k_msleep(RETRY_MS);
			continue;
		}

		ARRAY_FOR_EACH(connections, i) {
			connection = &connections[i];
			if (connection->sock < 0) {
				continue;
			}
			/*
			 * The service can need long for the message of another connection. So look
			 * for a waiting message before a connection is too late.
			 */
			late = !connection->started && k_uptime_get() >= connection->deadline;
			rc = 0;
			if (!atomic_get(&connection->closed) &&
			    (late || events[1 + i].revents != 0)) {
				rc = receive(connection);
			}
			if (rc < 0 || atomic_get(&connection->closed) ||
			    (late && !connection->started)) {
				LOG_DBG("Connection closed (%d)", rc);
				close_connection(connection);
			}
		}

		if (events[0].fd >= 0 && events[0].revents != 0) {
			accept_connection(server);
		}
	}
}

/* Read the address of the option. Return its length, or 0 if it is wrong. */
static net_socklen_t get_address(struct net_sockaddr_storage *address)
{
	struct net_sockaddr_in6 *address6 = (struct net_sockaddr_in6 *)address;
	struct net_sockaddr_in *address4 = (struct net_sockaddr_in *)address;
	const char *host = CONFIG_RPC_TCP_HOST;

	memset(address, 0, sizeof(*address));
	if (IS_ENABLED(CONFIG_NET_IPV6) &&
	    (host[0] == '\0' || zsock_inet_pton(NET_AF_INET6, host, &address6->sin6_addr) == 1)) {
		address6->sin6_family = NET_AF_INET6;
		address6->sin6_port = net_htons(CONFIG_RPC_TCP_PORT);
		return sizeof(*address6);
	}
	if (IS_ENABLED(CONFIG_NET_IPV4) &&
	    (host[0] == '\0' || zsock_inet_pton(NET_AF_INET, host, &address4->sin_addr) == 1)) {
		address4->sin_family = NET_AF_INET;
		address4->sin_port = net_htons(CONFIG_RPC_TCP_PORT);
		return sizeof(*address4);
	}

	return 0;
}

/* Return true if only programs on the same machine can connect. */
static bool is_loopback(const struct net_sockaddr_storage *address)
{
	if (IS_ENABLED(CONFIG_NET_IPV6) && address->ss_family == NET_AF_INET6) {
		return net_ipv6_is_addr_loopback(
			&((const struct net_sockaddr_in6 *)address)->sin6_addr);
	}

	return net_ipv4_is_addr_loopback(&((const struct net_sockaddr_in *)address)->sin_addr);
}

static int open_server(const struct net_sockaddr_storage *address, net_socklen_t size)
{
	int server = zsock_socket(address->ss_family, NET_SOCK_STREAM, NET_IPPROTO_TCP);
	int on = 1;
	int off = 0;
	int error;

	if (server < 0) {
		return -errno;
	}
	/* The firmware can start again directly after its end. */
	(void)zsock_setsockopt(server, ZSOCK_SOL_SOCKET, ZSOCK_SO_REUSEADDR, &on, sizeof(on));
	if (address->ss_family == NET_AF_INET6) {
		/* All addresses include those of IPv4. */
		(void)zsock_setsockopt(server, NET_IPPROTO_IPV6, ZSOCK_IPV6_V6ONLY, &off,
				       sizeof(off));
	}
	if (zsock_bind(server, (const struct net_sockaddr *)address, size) < 0 ||
	    zsock_listen(server, WAITING_CONNECTIONS) < 0) {
		error = errno;
		(void)zsock_close(server);
		return -error;
	}

	return server;
}

static void rpc_tcp_thread(void *p1, void *p2, void *p3)
{
	struct net_sockaddr_storage address;
	net_socklen_t size = get_address(&address);
	int last = 0;
	int server;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	if (size == 0) {
		LOG_ERR("Cannot use \"%s\": it is not an IP address, or it needs "
			"CONFIG_NET_IPV4 or CONFIG_NET_IPV6",
			CONFIG_RPC_TCP_HOST);
		return;
	}
	ARRAY_FOR_EACH_PTR(connections, connection) {
		connection->sock = -1;
	}

	/* The network can be late, for example because it waits for DHCP. */
	while (true) {
		server = open_server(&address, size);
		if (server >= 0) {
			break;
		}
		if (server != last) {
			LOG_ERR("Cannot use the address \"%s\", port %d (%d)", CONFIG_RPC_TCP_HOST,
				CONFIG_RPC_TCP_PORT, server);
			last = server;
		}
		k_msleep(RETRY_MS);
	}
	LOG_INF("Port %d at \"%s\"", CONFIG_RPC_TCP_PORT, CONFIG_RPC_TCP_HOST);
	if (!is_loopback(&address)) {
		LOG_WRN("There is no login: everybody in the network can control this device");
	}

	serve(server);
}

K_THREAD_DEFINE(rpc_tcp, CONFIG_RPC_TCP_STACK_SIZE, rpc_tcp_thread, NULL, NULL, NULL,
		K_PRIO_PREEMPT(CONFIG_RPC_TCP_THREAD_PRIORITY), 0, 0);
