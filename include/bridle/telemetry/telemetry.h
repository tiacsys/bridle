/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API of the telemetry service
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_TELEMETRY_TELEMETRY_H_
#define BRIDLE_INCLUDE_BRIDLE_TELEMETRY_TELEMETRY_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Publish measured values and events of a device
 * @defgroup telemetry Telemetry service
 * @ingroup services
 * @since 4.6
 * @version 0.1.0
 * @{
 */

/**
 * @name For sources
 *
 * A source reports samples, events and states. All functions of this part can run in an
 * interrupt, but not in a zero-latency interrupt. They never wait. They lock the interrupts for a
 * short time to copy the data. Without a reader, they keep nothing except the states.
 * @{
 */

/** @brief The type of the raw values in a group */
enum telemetry_type {
	/** Signed integer with 16 bits */
	TELEMETRY_I16,
	/** Signed integer with 32 bits */
	TELEMETRY_I32,
	/** Floating-point number with 32 bits */
	TELEMETRY_F32,
};

/** @brief A channel: one curve, value = raw value * scale + offset */
struct telemetry_channel {
	/** Name of the channel */
	const char *name;
	/** Unit of the value after the conversion, in UTF-8 */
	const char *unit;
	/** Factor for the raw value */
	float scale;
	/** Offset in the unit of the channel */
	float offset;
};

/** @cond INTERNAL_HIDDEN */
struct telemetry_block;

struct telemetry_loss {
	uint64_t first;
	uint64_t last;
	uint32_t count;
};

struct telemetry_group_data {
	/* The block that gets the next sample, or NULL */
	struct telemetry_block *open;
	/* Lost samples since the last block of this group */
	struct telemetry_loss lost;
};
/** @endcond */

/** @brief Channels that are sampled together, see TELEMETRY_GROUP_DEFINE() */
struct telemetry_group {
	/** Name of the group */
	const char *name;
	/** The channels */
	const struct telemetry_channel *channels;
	/** @cond INTERNAL_HIDDEN */
	struct telemetry_group_data *data;
	/** @endcond */
	/** Expected time between two samples in microseconds */
	uint32_t period_us;
	/** Type of the raw values of all channels */
	enum telemetry_type type;
	/** Number of channels */
	uint8_t channel_count;
};

/** @brief Number of bytes of a raw value */
#define TELEMETRY_TYPE_SIZE(_type) ((_type) == TELEMETRY_I16 ? sizeof(int16_t) : sizeof(int32_t))

/**
 * @brief Describe a channel in TELEMETRY_GROUP_DEFINE()
 *
 * @param _name Name of the channel, a string
 * @param _unit Unit of the value after the conversion, a string in UTF-8
 * @param _scale Factor for the raw value
 * @param _offset Offset in the unit of the channel
 */
#define TELEMETRY_CHANNEL(_name, _unit, _scale, _offset)                                           \
	{                                                                                          \
		.name = _name,                                                                     \
		.unit = _unit,                                                                     \
		.scale = _scale,                                                                   \
		.offset = _offset,                                                                 \
	}

/**
 * @brief Define a group of channels that are sampled together
 *
 * Use the real period of the source. A k_timer rounds its period up to whole ticks. If the real
 * period is different, the times of the samples move away from the expected times, and more blocks
 * are necessary.
 *
 * @param _id Name of the C variable. It is a global name, thus start it with the name of your
 *            service.
 * @param _name Name of the group, a string
 * @param _type Type of the raw values, see @ref telemetry_type
 * @param _period_us Expected time between two samples in microseconds
 * @param ... The channels, each with TELEMETRY_CHANNEL()
 */
#define TELEMETRY_GROUP_DEFINE(_id, _name, _type, _period_us, ...)                                 \
	static const struct telemetry_channel _id##_channels[] = {__VA_ARGS__};                    \
	BUILD_ASSERT((_period_us) > 0, "The period must not be 0");                                \
	BUILD_ASSERT(ARRAY_SIZE(_id##_channels) > 0, "A group needs a channel");                   \
	BUILD_ASSERT(ARRAY_SIZE(_id##_channels) <= UINT8_MAX, "Too many channels");                \
	BUILD_ASSERT(ARRAY_SIZE(_id##_channels) * TELEMETRY_TYPE_SIZE(_type) <=                    \
			     CONFIG_TELEMETRY_BLOCK_SIZE,                                          \
		     "One sample of this group is larger than CONFIG_TELEMETRY_BLOCK_SIZE");       \
	static struct telemetry_group_data _id##_data;                                             \
	const STRUCT_SECTION_ITERABLE(telemetry_group, _id) = {                                    \
		.name = _name,                                                                     \
		.channels = _id##_channels,                                                        \
		.data = &_id##_data,                                                               \
		.period_us = _period_us,                                                           \
		.type = _type,                                                                     \
		.channel_count = ARRAY_SIZE(_id##_channels),                                       \
	}

/** @brief The type of the value in an event */
enum telemetry_value_type {
	/** No value */
	TELEMETRY_VALUE_NULL,
	/** Text */
	TELEMETRY_VALUE_TEXT,
	/** Integer */
	TELEMETRY_VALUE_INTEGER,
	/** Floating-point number */
	TELEMETRY_VALUE_REAL,
	/** true or false */
	TELEMETRY_VALUE_BOOLEAN,
};

/** @brief The value of an event or a state */
struct telemetry_value {
	/** The type selects the member of the union. */
	enum telemetry_value_type type;
	union {
		/** Text in UTF-8, only necessary until the function returns */
		const char *text;
		/** Integer */
		int64_t integer;
		/** Floating-point number */
		float real;
		/** true or false */
		bool boolean;
	};
};

/** @brief Make an empty value */
static inline struct telemetry_value telemetry_null(void)
{
	struct telemetry_value value = {.type = TELEMETRY_VALUE_NULL};

	return value;
}

/**
 * @brief Make a value from a text
 *
 * The service keeps up to @kconfig{CONFIG_TELEMETRY_TEXT_SIZE} bytes, and never cuts a character
 * into two parts. In a message, it replaces each byte that is not UTF-8 with a question mark.
 */
static inline struct telemetry_value telemetry_text(const char *text)
{
	struct telemetry_value value = {.type = TELEMETRY_VALUE_TEXT};

	value.text = text;

	return value;
}

/** @brief Make a value from an integer */
static inline struct telemetry_value telemetry_integer(int64_t integer)
{
	struct telemetry_value value = {.type = TELEMETRY_VALUE_INTEGER};

	value.integer = integer;

	return value;
}

/** @brief Make a value from a floating-point number */
static inline struct telemetry_value telemetry_real(float real)
{
	struct telemetry_value value = {.type = TELEMETRY_VALUE_REAL};

	value.real = real;

	return value;
}

/** @brief Make a value from true or false */
static inline struct telemetry_value telemetry_boolean(bool boolean)
{
	struct telemetry_value value = {.type = TELEMETRY_VALUE_BOOLEAN};

	value.boolean = boolean;

	return value;
}

/** @cond INTERNAL_HIDDEN */
struct telemetry_state_data {
	uint64_t at;
	/* The text of a value is in the array below. */
	struct telemetry_value value;
	size_t length;
	char text[CONFIG_TELEMETRY_TEXT_SIZE];
	/* The reader that knows this state from its hello message */
	uint32_t session;
	/* The reader did not get the last change. */
	bool behind;
};
/** @endcond */

/** @brief A state: the last known value is available to each new reader */
struct telemetry_state {
	/** Name of the service */
	const char *source;
	/** What the state describes */
	const char *kind;
	/** @cond INTERNAL_HIDDEN */
	struct telemetry_state_data *data;
	/** @endcond */
};

/**
 * @brief Define a state
 *
 * @param _id Name of the C variable. It is a global name, thus start it with the name of your
 *            service.
 * @param _source Name of the service, a string
 * @param _kind What the state describes, a string
 */
#define TELEMETRY_STATE_DEFINE(_id, _source, _kind)                                                \
	static struct telemetry_state_data _id##_data;                                             \
	const STRUCT_SECTION_ITERABLE(telemetry_state, _id) = {                                    \
		.source = _source,                                                                 \
		.kind = _kind,                                                                     \
		.data = &_id##_data,                                                               \
	}

/**
 * @brief Get the time for a sample, an event or a state
 *
 * Take the time when you measure.
 *
 * @return The time since the start of the device in microseconds. The precision is one tick of
 *         the kernel, see @kconfig{CONFIG_SYS_CLOCK_TICKS_PER_SEC}.
 */
static inline uint64_t telemetry_now(void)
{
	return k_ticks_to_us_floor64(k_uptime_ticks());
}

/**
 * @brief Report samples of a group
 *
 * If a sample is not at the expected time, the service starts a new block. Then the gap stays
 * visible. The limit is @kconfig{CONFIG_TELEMETRY_TOLERANCE_US}. If the buffer is full, the
 * samples are lost, and the reader gets their number.
 *
 * The samples of one group must come from one place, in the order of their times.
 *
 * @param group The group
 * @param at Time of the first sample, see telemetry_now()
 * @param samples The raw values: one for each channel, sample by sample, in the type of the group
 * @param count Number of samples. A sample has one value for each channel.
 */
void telemetry_samples(const struct telemetry_group *group, uint64_t at, const void *samples,
		       size_t count);

/**
 * @brief Report an event
 *
 * The service copies the texts. It keeps up to @kconfig{CONFIG_TELEMETRY_NAME_SIZE} bytes of
 * @p source and of @p kind. If the buffer for events is full, the event is lost, and the reader
 * gets the number of lost events.
 *
 * @param at Time of the event, see telemetry_now()
 * @param source Name of the service that reports the event
 * @param kind What happened
 * @param value A value that belongs to the event, or telemetry_null()
 */
void telemetry_event(uint64_t at, const char *source, const char *kind,
		     struct telemetry_value value);

/**
 * @brief Report an event that comes seldom and must not get lost
 *
 * Like telemetry_event(), but the event can also use one half of the part of the buffer that
 * events cannot use. So many other events do not push it out. A quarter of the buffer stays
 * for the changes of states. Use this function only for a few events that come seldom, for
 * example some at the start of a run. Do not use it for events that can come all the time,
 * or it does not help the rare ones.
 *
 * @param at Time of the event, see telemetry_now()
 * @param source Name of the service that reports the event
 * @param kind What happened
 * @param value A value that belongs to the event, or telemetry_null()
 */
void telemetry_event_rare(uint64_t at, const char *source, const char *kind,
			  struct telemetry_value value);

/**
 * @brief Set a state
 *
 * If the value is different from the last one, the reader gets an event. If this event is lost,
 * the reader gets the last value later.
 *
 * @param state The state
 * @param at Time of the change, see telemetry_now()
 * @param value The new value
 */
void telemetry_state_set(const struct telemetry_state *state, uint64_t at,
			 struct telemetry_value value);

/**
 * @brief Measure one sample of a polled group, see TELEMETRY_POLLED_GROUP_DEFINE()
 *
 * The service calls the function when the group is due, and only while there is a reader. It
 * runs in the system work queue. It must be short and must not wait: all other work of this
 * queue waits for it.
 *
 * @param values Where to write the raw values: one for each channel, in the type of the group
 * @param first This is the first call for this reader. A function that needs the value of the
 *              last call, for example for an average, starts again here.
 *
 * @retval 0 Success, the service reports the values.
 * @return A negative error code if there are no values. The reader sees a gap.
 */
typedef int (*telemetry_poll_t)(void *values, bool first);

/** @cond INTERNAL_HIDDEN */
struct telemetry_poll_data {
	/* The next grid step at which the group is due */
	uint64_t next;
	/* The reader of the value above */
	uint32_t session;
	bool first;
};

/* The start of the messages of the build for a wrong rate */
#define Z_TELEMETRY_RATE(_name, _rate_hz) "Group " _name ": the rate " STRINGIFY(_rate_hz) " Hz "

struct telemetry_poll {
	const struct telemetry_group *group;
	telemetry_poll_t function;
	void *values;
	struct telemetry_poll_data *data;
	/* Grid steps between two samples */
	uint32_t steps;
};
/** @endcond */

/**
 * @brief Define a group that the service samples
 *
 * The service calls the function of the group. All polled groups use one time grid:
 * @p _rate_hz must divide @kconfig{CONFIG_TELEMETRY_RATE_MAX_HZ}, and the samples are at
 * whole multiples of the period since the start of the device. Groups that are due at the
 * same time get the same time.
 *
 * The group needs @kconfig{CONFIG_TELEMETRY_POLL}. Select it in the Kconfig option of your
 * service.
 *
 * @param _id Name of the C variable of the group, see TELEMETRY_GROUP_DEFINE()
 * @param _name Name of the group, a string
 * @param _type Type of the raw values, see @ref telemetry_type
 * @param _rate_hz Samples in a second. It is not higher than
 *                 @kconfig{CONFIG_SYS_CLOCK_TICKS_PER_SEC}.
 * @param _function Function that measures a sample, see @ref telemetry_poll_t
 * @param ... The channels, each with TELEMETRY_CHANNEL()
 */
#if defined(CONFIG_TELEMETRY_POLL) || defined(__DOXYGEN__)
#define TELEMETRY_POLLED_GROUP_DEFINE(_id, _name, _type, _rate_hz, _function, ...)                 \
	BUILD_ASSERT(                                                                              \
		(_rate_hz) > 0 && CONFIG_TELEMETRY_RATE_MAX_HZ % MAX(_rate_hz, 1) == 0,            \
		Z_TELEMETRY_RATE(_name, _rate_hz) "does not divide CONFIG_TELEMETRY_RATE_MAX_HZ"); \
	BUILD_ASSERT((_rate_hz) <= CONFIG_SYS_CLOCK_TICKS_PER_SEC,                                 \
		     Z_TELEMETRY_RATE(_name,                                                       \
				      _rate_hz) "is higher than CONFIG_SYS_CLOCK_TICKS_PER_SEC");  \
	TELEMETRY_GROUP_DEFINE(_id, _name, _type, USEC_PER_SEC / MAX(_rate_hz, 1), __VA_ARGS__);   \
	/* 4 bytes for each value are enough for all types. */                                     \
	static uint32_t _id##_values[ARRAY_SIZE(_id##_channels)];                                  \
	static struct telemetry_poll_data _id##_poll_data;                                         \
	static const STRUCT_SECTION_ITERABLE(telemetry_poll, _id##_poll) = {                       \
		.group = &_id,                                                                     \
		.function = _function,                                                             \
		.values = _id##_values,                                                            \
		.data = &_id##_poll_data,                                                          \
		.steps = CONFIG_TELEMETRY_RATE_MAX_HZ / MAX(_rate_hz, 1),                          \
	}
#else
#define TELEMETRY_POLLED_GROUP_DEFINE(_id, _name, _type, _rate_hz, _function, ...)                 \
	BUILD_ASSERT(0, "Group " _name ": a polled group needs CONFIG_TELEMETRY_POLL")
#endif

/** @} */

/**
 * @name For a reader
 *
 * A reader takes the messages and sends them to a PC, for example through a WebSocket. There is
 * one reader at a time. These functions must not run in an interrupt.
 * @{
 */

/** @brief A reader, set by telemetry_open() */
struct telemetry_reader {
	/** @cond INTERNAL_HIDDEN */
	uint32_t session;
	/** @endcond */
};

/**
 * @brief Start to read
 *
 * From now on, the service keeps data for this reader.
 *
 * @param reader The reader. If it is open already, the error changes nothing, and it stays open.
 *               After an error with another reader, telemetry_close() with it does nothing.
 *
 * @retval 0 Success
 * @retval -EBUSY There is a reader already, or its telemetry_close() is not complete.
 */
int telemetry_open(struct telemetry_reader *reader);

/**
 * @brief Read the next message
 *
 * The first message is hello. States that do not fit into it follow directly as events. Each
 * message is complete, in CBOR, and matches the schema in
 * @c subsys/telemetry/telemetry.cddl. The function waits until there is a message. A block that
 * is not full becomes a message after @kconfig{CONFIG_TELEMETRY_BLOCK_TIME_MS}.
 *
 * Do not abort a thread that is in this function. Call telemetry_close() from another thread. If
 * an abort happens, telemetry_close() still works, as long as the object of the aborted thread
 * exists and no new thread uses it.
 *
 * @param reader The reader
 * @param buffer Buffer for the message
 * @param size Size of the buffer, at least @kconfig{CONFIG_TELEMETRY_MESSAGE_SIZE}
 * @param timeout How long to wait for a message
 *
 * @return The number of bytes in the message, or a negative error code
 * @retval -EAGAIN There was no message in this time.
 * @retval -ENOTCONN The reader is closed.
 * @retval -EBUSY Another thread reads with this reader.
 * @retval -EINVAL The buffer is too small.
 * @retval -EMSGSIZE The groups do not fit into the hello message. Use a larger
 *         @kconfig{CONFIG_TELEMETRY_MESSAGE_SIZE}, the log has the value.
 */
int telemetry_read(struct telemetry_reader *reader, uint8_t *buffer, size_t size,
		   k_timeout_t timeout);

/**
 * @brief Stop to read
 *
 * Another thread can be in telemetry_read(). Then this function ends the wait there, and returns
 * after telemetry_read() does not use the buffer any more. All data that was not read is
 * discarded. It is safe to close a reader two times, also from two threads: both wait until
 * telemetry_read() does not use the buffer.
 *
 * @param reader The reader
 */
void telemetry_close(struct telemetry_reader *reader);

/** @} */

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_TELEMETRY_TELEMETRY_H_ */
