/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API of the RPC service
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_RPC_RPC_H_
#define BRIDLE_INCLUDE_BRIDLE_RPC_RPC_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/slist.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Call the functions of a device from a program, for example on a PC
 * @defgroup rpc RPC service
 * @ingroup services
 * @since 4.6
 * @version 0.1.0
 *
 * A service offers a group of methods. The client reads the description of all groups from the
 * device. The messages are in @c subsys/rpc/rpc.cddl.
 *
 * One small file connects a service to the RPC. This is a complete example:
 *
 * @code{.c}
 * RPC_GROUP_DEFINE(heater, "Keeps the block at a temperature");
 *
 * struct target {
 *         float target;
 * };
 *
 * struct state {
 *         float temperature;
 *         bool reached;
 * };
 *
 * // The limits of this device, in °C
 * static struct rpc_limits target_limits(void)
 * {
 *         return (struct rpc_limits){heater_min_target() / 1000.0, heater_max_target() / 1000.0};
 * }
 *
 * static int set(struct rpc_call *call, const struct target *params, struct rpc_none *result)
 * {
 *         int rc = heater_set(lroundf(params->target * 1000));
 *
 *         if (rc == -EIO) {
 *                 return rpc_fail(call, RPC_ERROR_FAILED, NULL, "The heater has a fault");
 *         }
 *         // -ERANGE becomes RPC_ERROR_OUT_OF_RANGE.
 *         return rc;
 * }
 *
 * static int get(struct rpc_call *call, const struct rpc_none *params, struct state *result)
 * {
 *         struct heater_state state;
 *
 *         heater_get(&state);
 *         result->temperature = state.temperature_mc / 1000.0f;
 *         result->reached = state.reached;
 *         return 0;
 * }
 *
 * RPC_METHOD_DEFINE(heater, set, RPC_CONTROLS, "Set the target and switch the heater on", set,
 *                   RPC_PARAMS(struct target,
 *                              RPC_PARAM(target, "°C", RPC_LIMITS_FROM(target_limits),
 *                                        RPC_REQUIRED, "Temperature to hold")),
 *                   RPC_NO_RESULT);
 *
 * RPC_METHOD_DEFINE(heater, state, RPC_READS, "Read the state", get, RPC_NO_PARAMS,
 *                   RPC_RESULT(struct state,
 *                              RPC_FIELD(temperature, "°C", "Measured temperature"),
 *                              RPC_FIELD(reached, "", "The block has the target temperature")));
 * @endcode
 *
 * The macros for groups and methods work only in C, not in C++.
 *
 * Lists
 * =====
 *
 * A result has no lists. A method for a list has the index of one entry as a parameter, from 0,
 * and returns this entry. After the last one it returns @ref RPC_ERROR_NOT_FOUND. If the list can
 * change, the client compares the names and reads it again.
 *
 * Large data
 * ==========
 *
 * Data that is larger than a message goes to the device in several calls. The service needs no
 * extra messages for this, because it runs each call of a session once and in order. A service that
 * receives a file offers three methods:
 *
 * - @b begin with the name, the size and the CRC-32 of the file. It removes a transfer that is not
 *   complete.
 * - @b write with the offset and a parameter of the type struct rpc_bytes. The offset must be the
 *   number of bytes that the service already has. Otherwise the method returns
 *   @ref RPC_ERROR_BAD_STATE.
 * - @b finish without parameters. It compares the size and the CRC-32. Only then the new file
 *   replaces an old one.
 *
 * When the session ends, the service removes a transfer that is not complete, see
 * RPC_LISTENER_DEFINE(). A new session begins again.
 * @{
 */

/**
 * @name Values
 *
 * A method gets its parameters in a structure, and writes its result to another one. The type of
 * each member selects the type in the messages:
 *
 * | Member               | Type      | Parameter | Result |
 * |----------------------|-----------|-----------|--------|
 * | bool                 | "bool"    | yes       | yes    |
 * | int32_t              | "i32"     | yes       | yes    |
 * | uint32_t             | "u32"     | yes       | yes    |
 * | int64_t              | "i64"     | yes       | yes    |
 * | float                | "f32"     | yes       | yes    |
 * | const char *         | "text"    | yes       | yes    |
 * | char [n]             | "text"    | yes       | yes    |
 * | struct rpc_bytes     | "bytes"   | yes       | yes    |
 * | struct rpc_values    | "values"  | yes       | no     |
 *
 * Another type is an error of the build. All texts are in UTF-8 and have a zero at the end. In a
 * result, a text that is NULL and a float that is not a number mean "no value". What a pointer in
 * a result points to must stay valid after the method, thus it must not be on the stack. For a
 * text that the method makes, use an array.
 * @{
 */

/** @brief Data in a parameter or in a result */
struct rpc_bytes {
	/** The data. In a parameter, it is never NULL and valid only until the method returns. */
	const uint8_t *data;
	/** Number of bytes */
	size_t size;
};

/** @brief The type of a value in struct rpc_values */
enum rpc_value_type {
	/** true or false */
	RPC_VALUE_BOOL,
	/** Integer */
	RPC_VALUE_INTEGER,
	/** Floating-point number, never infinite and always a number */
	RPC_VALUE_REAL,
	/** Text */
	RPC_VALUE_TEXT,
};

/** @brief A value with a name */
struct rpc_value {
	/** Name */
	const char *name;
	/** The type selects the member of the union. */
	enum rpc_value_type type;
	union {
		/** true or false */
		bool boolean;
		/** Integer */
		int64_t integer;
		/** Floating-point number */
		double real;
		/** Text */
		const char *text;
	};
};

/**
 * @brief Values with names that the description does not contain
 *
 * For example the parameters of a script. The service makes sure that no name comes two times. All
 * of it is valid only until the method returns.
 */
struct rpc_values {
	/** The values, in the order of the message */
	const struct rpc_value *items;
	/** Number of values, up to @kconfig{CONFIG_RPC_VALUES_MAX}. The description has this limit.
	 */
	size_t count;
};

/** @brief The structure of a method without parameters or without a result */
struct rpc_none {};

/**
 * @brief Smallest and largest value
 *
 * For a float, the service rounds the limits and the value to 32 bits before it compares them.
 * Thus a method can get a value that is a little outside, for example 95.300003 for 95.3. Round it
 * when you convert it to an integer.
 */
struct rpc_limits {
	/** Smallest value */
	double min;
	/** Largest value */
	double max;
};

/** @} */

/**
 * @name Methods
 * @{
 */

/** @brief The error codes in the messages */
enum rpc_error {
	/** The message does not match the schema. */
	RPC_ERROR_MALFORMED = 1,
	/** The device does not know this version of the protocol. */
	RPC_ERROR_VERSION = 2,
	/** The device has another client. */
	RPC_ERROR_REFUSED = 3,
	/** There is no session. */
	RPC_ERROR_CLOSED = 4,
	/** There is no such method. */
	RPC_ERROR_NO_METHOD = 5,
	/** A parameter is missing, unknown, or has the wrong type. */
	RPC_ERROR_BAD_PARAM = 6,
	/** A parameter is outside of its limits. */
	RPC_ERROR_OUT_OF_RANGE = 7,
	/** Another service has a claim, or the service itself is busy. */
	RPC_ERROR_BUSY = 8,
	/** The thing with this name or number does not exist. */
	RPC_ERROR_NOT_FOUND = 9,
	/** The call is not possible now, for example before the pump is homed. */
	RPC_ERROR_BAD_STATE = 10,
	/** The device has a fault. */
	RPC_ERROR_FAILED = 11,
	/** The answer is longer than a message. The method did run. */
	RPC_ERROR_TOO_LARGE = 12,
};

/** @brief What a method does. A claim blocks only @ref RPC_CONTROLS. */
enum rpc_access {
	/** The method only reads. It works during a claim. */
	RPC_READS,
	/** The method changes something. During a claim it returns @ref RPC_ERROR_BUSY. */
	RPC_CONTROLS,
	/**
	 * The method changes something, and no claim blocks it. This is only for methods that must
	 * always work, for example to stop a script.
	 */
	RPC_ALWAYS,
};

/** @brief The current call, for rpc_fail() */
struct rpc_call;

/**
 * @brief End a method with an error
 *
 * @code{.c}
 * return rpc_fail(call, RPC_ERROR_OUT_OF_RANGE, "volume", "%d µl do not fit", volume);
 * @endcode
 *
 * @param call The call that the method got
 * @param error The code for the program
 * @param wrong Name of the wrong parameter, a constant string, or NULL
 * @param format Format of the text for a person, as for printf(). The service keeps up to
 *               @kconfig{CONFIG_RPC_ERROR_TEXT_SIZE} bytes.
 *
 * @return A negative value. The method returns it.
 */
int rpc_fail(struct rpc_call *call, enum rpc_error error, const char *wrong, const char *format,
	     ...) __printf_like(4, 5);

/** @brief A group of methods, see RPC_GROUP_DEFINE() */
struct rpc_group {
	/** Name of the group */
	const char *name;
	/** Help text */
	const char *help;
};

/**
 * @brief Define a group of methods
 *
 * The name must be a name in C without quotation marks, up to 31 characters. Thus it is also a name
 * in other languages, and two groups with the same name give an error of the linker. The name "rpc"
 * belongs to the service.
 *
 * @param _group Name of the group, for example heater
 * @param _help Help text, a string
 */
#define RPC_GROUP_DEFINE(_group, _help)                                                            \
	BUILD_ASSERT(sizeof(#_group) <= 32, "The name " #_group " is longer than 31 characters");  \
	BUILD_ASSERT(sizeof("" _help) > 1, "The group " #_group " needs a help text");             \
	const STRUCT_SECTION_ITERABLE(rpc_group, rpc_group_##_group) = {                           \
		.name = #_group,                                                                   \
		.help = _help,                                                                     \
	}

/**
 * @brief Declare a group that another file defines
 *
 * This is necessary only if the methods or the claim of a group are not in the file of
 * RPC_GROUP_DEFINE().
 *
 * @param _group Name of the group
 */
#define RPC_GROUP_DECLARE(_group) extern const struct rpc_group rpc_group_##_group

/**
 * @brief Get a pointer to a group of this file, for rpc_claim_blocks()
 *
 * @param _group Name of the group
 */
#define RPC_GROUP(_group) (&rpc_group_##_group)

/** @cond INTERNAL_HIDDEN */
enum rpc_type {
	Z_RPC_TYPE_WRONG,
	Z_RPC_TYPE_BOOL,
	Z_RPC_TYPE_I32,
	Z_RPC_TYPE_U32,
	Z_RPC_TYPE_I64,
	Z_RPC_TYPE_F32,
	Z_RPC_TYPE_TEXT,
	Z_RPC_TYPE_BYTES,
	Z_RPC_TYPE_VALUES,
};

enum rpc_limits_kind {
	Z_RPC_LIMITS_NONE,
	Z_RPC_LIMITS_FIXED,
	Z_RPC_LIMITS_FUNCTION,
};

enum rpc_default_kind {
	Z_RPC_DEFAULT_NONE,
	Z_RPC_DEFAULT_NUMBER, /* also true and false */
	Z_RPC_DEFAULT_TEXT,
	Z_RPC_DEFAULT_EMPTY,
	Z_RPC_DEFAULT_FUNCTION,
};

/* A field of a result, and the first part of a parameter */
struct rpc_field {
	const char *name;
	const char *unit;
	const char *help;
	uint16_t offset;
	/* Size of the array for a text, or 0 for all other types */
	uint16_t array_size;
	uint8_t type;
};

struct rpc_param {
	struct rpc_field field;
	uint8_t limits_kind;
	uint8_t default_kind;
	struct rpc_limits limits;
	struct rpc_limits (*get_limits)(void);
	double default_number;
	const char *default_text;
	double (*get_default)(void);
};

struct rpc_method {
	const struct rpc_group *group;
	const char *name;
	const char *help;
	int (*run)(struct rpc_call *call, const void *params, void *result);
	const struct rpc_param *params;
	const struct rpc_field *fields;
	uint16_t params_size;
	uint16_t result_size;
	uint8_t param_count;
	uint8_t field_count;
	uint8_t access;
};

/* A check inside of an initializer. The value is 0. */
/* clang-format off */
#define Z_RPC_CHECK(_condition, _message)                                                          \
	(0 * sizeof(struct { _Static_assert(_condition, _message); char unused; }))
/* clang-format on */

#define Z_RPC_MEMBER(_struct, _member) (((_struct *)0)->_member)

#define Z_RPC_IS(_struct, _member, _type)                                                          \
	__builtin_types_compatible_p(__typeof__(Z_RPC_MEMBER(_struct, _member)), _type)

#define Z_RPC_IS_ARRAY(_struct, _member)                                                           \
	Z_RPC_IS(_struct, _member, char[sizeof(Z_RPC_MEMBER(_struct, _member))])

/* The basic types too, because int32_t is a long in some toolchains */
#define Z_RPC_IS_SIGNED(_struct, _member)                                                          \
	(Z_RPC_IS(_struct, _member, int) || Z_RPC_IS(_struct, _member, long) ||                    \
	 Z_RPC_IS(_struct, _member, long long))
#define Z_RPC_IS_UNSIGNED(_struct, _member)                                                        \
	(Z_RPC_IS(_struct, _member, unsigned int) || Z_RPC_IS(_struct, _member, unsigned long))

#define Z_RPC_HAS_SIZE(_struct, _member, _type)                                                    \
	(sizeof(Z_RPC_MEMBER(_struct, _member)) == sizeof(_type))

/* clang-format off */
#define Z_RPC_TYPE(_struct, _member)                                                               \
	(Z_RPC_IS(_struct, _member, bool) ? Z_RPC_TYPE_BOOL :                                      \
	 Z_RPC_IS_SIGNED(_struct, _member) && Z_RPC_HAS_SIZE(_struct, _member, int32_t) ?          \
		Z_RPC_TYPE_I32 :                                                                   \
	 Z_RPC_IS_UNSIGNED(_struct, _member) && Z_RPC_HAS_SIZE(_struct, _member, uint32_t) ?       \
		Z_RPC_TYPE_U32 :                                                                   \
	 Z_RPC_IS_SIGNED(_struct, _member) ? Z_RPC_TYPE_I64 :                                      \
	 Z_RPC_IS(_struct, _member, float) ? Z_RPC_TYPE_F32 :                                      \
	 Z_RPC_IS(_struct, _member, const char *) || Z_RPC_IS_ARRAY(_struct, _member) ?            \
		Z_RPC_TYPE_TEXT :                                                                  \
	 Z_RPC_IS(_struct, _member, struct rpc_bytes) ? Z_RPC_TYPE_BYTES :                         \
	 Z_RPC_IS(_struct, _member, struct rpc_values) ? Z_RPC_TYPE_VALUES : Z_RPC_TYPE_WRONG)
/* clang-format on */

#define Z_RPC_ARRAY_SIZE(_struct, _member)                                                         \
	(Z_RPC_IS_ARRAY(_struct, _member) ? sizeof(Z_RPC_MEMBER(_struct, _member)) : 0)

#define Z_RPC_HAS_LENGTH(_type) ((_type) == Z_RPC_TYPE_TEXT || (_type) == Z_RPC_TYPE_BYTES)
#define Z_RPC_IS_NUMBER(_type)  ((_type) >= Z_RPC_TYPE_I32 && (_type) <= Z_RPC_TYPE_F32)

/* The range of a type. A double has all integers only up to 2^53. For a text, it is the length. */
#define Z_RPC_TYPE_MIN(_type)                                                                      \
	((_type) == Z_RPC_TYPE_I32   ? -2147483648.0                                               \
	 : (_type) == Z_RPC_TYPE_I64 ? -9007199254740992.0                                         \
	 : (_type) == Z_RPC_TYPE_F32 ? -3.4028234e38                                               \
				     : 0.0)
#define Z_RPC_TYPE_MAX(_type, _array)                                                              \
	((_type) == Z_RPC_TYPE_BOOL              ? 1.0                                             \
	 : (_type) == Z_RPC_TYPE_I32             ? 2147483647.0                                    \
	 : (_type) == Z_RPC_TYPE_U32             ? 4294967295.0                                    \
	 : (_type) == Z_RPC_TYPE_I64             ? 9007199254740992.0                              \
	 : (_type) == Z_RPC_TYPE_F32             ? 3.4028234e38                                    \
	 : Z_RPC_HAS_LENGTH(_type) && _array > 0 ? _array - 1.0                                    \
	 : Z_RPC_HAS_LENGTH(_type)               ? CONFIG_RPC_MESSAGE_SIZE                         \
						 : 0.0)

#define Z_RPC_IS_WHOLE(_type, _number)                                                             \
	((_type) == Z_RPC_TYPE_F32 || (double)(int64_t)(_number) == (_number))

#define Z_RPC_FIELD(_struct, _member, _unit, _help, _check)                                        \
	{                                                                                          \
		.name = #_member,                                                                  \
		.unit = _unit,                                                                     \
		.help = _help,                                                                     \
		.offset = offsetof(_struct, _member) + _check +                                    \
			  Z_RPC_CHECK(Z_RPC_TYPE(_struct, _member) != Z_RPC_TYPE_WRONG,            \
				      #_member ": the RPC does not support this type") +           \
			  Z_RPC_CHECK(sizeof("" _help) > 1, #_member " needs a help text"),        \
		.array_size = Z_RPC_ARRAY_SIZE(_struct, _member),                                  \
		.type = Z_RPC_TYPE(_struct, _member),                                              \
	}

/* The limits are (kind, min, max, function), the default is (kind, number, text, function). */
#define Z_RPC_FIRST(_a, ...)              _a
#define Z_RPC_SECOND(_a, _b, ...)         _b
#define Z_RPC_THIRD(_a, _b, _c, ...)      _c
#define Z_RPC_FOURTH(_a, _b, _c, _d, ...) _d

#define Z_RPC_PARAM(_struct, _member, _unit, _limits, _default, _help)                             \
	{                                                                                          \
		.field = Z_RPC_FIELD(_struct, _member, _unit, _help, 0),                           \
		.limits_kind =                                                                     \
			Z_RPC_FIRST _limits +                                                      \
			Z_RPC_PARAM_CHECKS(#_member, Z_RPC_TYPE(_struct, _member),                 \
					   Z_RPC_ARRAY_SIZE(_struct, _member),                     \
					   Z_RPC_FIRST _limits, (double)(Z_RPC_SECOND _limits),    \
					   (double)(Z_RPC_THIRD _limits), Z_RPC_FIRST _default,    \
					   (double)(Z_RPC_SECOND _default)),                       \
		.default_kind = Z_RPC_FIRST _default,                                              \
		.limits = {.min = Z_RPC_SECOND _limits, .max = Z_RPC_THIRD _limits},               \
		.get_limits = Z_RPC_FOURTH _limits,                                                \
		.default_number = Z_RPC_SECOND _default,                                           \
		.default_text = Z_RPC_THIRD _default,                                              \
		.get_default = Z_RPC_FOURTH _default,                                              \
	}

#define Z_RPC_PARAM_CHECKS(_name, _type, _array, _limits, _min, _max, _default, _number)           \
	(Z_RPC_CHECK((_limits) == Z_RPC_LIMITS_NONE || Z_RPC_IS_NUMBER(_type) ||                   \
			     Z_RPC_HAS_LENGTH(_type),                                              \
		     _name ": this type has no limits") +                                          \
	 Z_RPC_CHECK((_limits) != Z_RPC_LIMITS_FIXED || (_min) <= _max,                            \
		     _name ": the smallest value is larger than the largest one") +                \
	 Z_RPC_CHECK((_limits) != Z_RPC_LIMITS_FIXED || ((_min) >= Z_RPC_TYPE_MIN(_type) &&        \
							 (_max) <= Z_RPC_TYPE_MAX(_type, _array)), \
		     _name ": the limits do not fit into the type") +                              \
	 Z_RPC_CHECK(Z_RPC_IS_WHOLE(_type, _min) && Z_RPC_IS_WHOLE(_type, _max),                   \
		     _name ": the limits must be whole numbers") +                                 \
	 Z_RPC_CHECK(Z_RPC_IS_WHOLE(_type, _number),                                               \
		     _name ": the default must be a whole number") +                               \
	 Z_RPC_CHECK((_default) == Z_RPC_DEFAULT_NONE ||                                           \
			     ((_default) == Z_RPC_DEFAULT_TEXT && _type == Z_RPC_TYPE_TEXT) ||     \
			     ((_default) == Z_RPC_DEFAULT_EMPTY &&                                 \
			      (_type == Z_RPC_TYPE_BYTES || _type == Z_RPC_TYPE_VALUES)) ||        \
			     (((_default) == Z_RPC_DEFAULT_NUMBER ||                               \
			       (_default) == Z_RPC_DEFAULT_FUNCTION) &&                            \
			      (_type == Z_RPC_TYPE_BOOL || Z_RPC_IS_NUMBER(_type))),               \
		     _name ": the default has the wrong type") +                                   \
	 Z_RPC_CHECK((_default) != Z_RPC_DEFAULT_NUMBER ||                                         \
			     ((_number) >= Z_RPC_TYPE_MIN(_type) &&                                \
			      (_number) <= Z_RPC_TYPE_MAX(_type, _array) &&                        \
			      ((_limits) != Z_RPC_LIMITS_FIXED ||                                  \
			       ((_number) >= (_min) && (_number) <= (_max)))),                     \
		     _name ": the default is outside of the limits"))

#define Z_RPC_RESULT_FIELD(_struct, _member, _unit, _help)                                         \
	Z_RPC_FIELD(_struct, _member, _unit, _help,                                                \
		    Z_RPC_CHECK(Z_RPC_TYPE(_struct, _member) != Z_RPC_TYPE_VALUES,                 \
				#_member ": this type is only for parameters"))

/* A list is (how to expand it, structure, entries). Each entry is in parentheses. */
/* clang-format off */
#define Z_RPC_EACH(_macro, _struct, ...)                                                           \
	FOR_EACH_FIXED_ARG(Z_RPC_ENTRY_##_macro, (,), _struct, __VA_ARGS__)
/* clang-format on */
#define Z_RPC_NOTHING(...)
#define Z_RPC_CALL(_macro, ...)            _macro(__VA_ARGS__)
#define Z_RPC_ENTRY_PARAM(_entry, _struct) Z_RPC_CALL(Z_RPC_PARAM, _struct, __DEBRACKET _entry)
#define Z_RPC_ENTRY_FIELD(_entry, _struct)                                                         \
	Z_RPC_CALL(Z_RPC_RESULT_FIELD, _struct, __DEBRACKET _entry)

#define Z_RPC_LIST_PARAMS(_expand, _struct, ...)  _expand(PARAM, _struct, __VA_ARGS__)
#define Z_RPC_LIST_FIELDS(_expand, _struct, ...)  _expand(FIELD, _struct, __VA_ARGS__)
#define Z_RPC_LIST_MEMBERS(_expand, _struct, ...) _expand##_MEMBER(_struct, __VA_ARGS__)
#define Z_RPC_STRUCT(_expand, _struct, ...)       _struct

/*
 * A structure with the described members. If it has another size, a member of the original one is
 * missing or at another place. The same member two times is an error too.
 */
#define Z_RPC_EACH_MEMBER(_struct, ...)                                                            \
	FOR_EACH_FIXED_ARG(Z_RPC_ENTRY_MEMBER, (), _struct, __VA_ARGS__)
#define Z_RPC_NOTHING_MEMBER(...)
#define Z_RPC_ENTRY_MEMBER(_entry, _struct) Z_RPC_CALL(Z_RPC_COPY, _struct, Z_RPC_FIRST _entry)
#define Z_RPC_COPY(_struct, _member)        __typeof__(Z_RPC_MEMBER(_struct, _member)) _member;
#define Z_RPC_CHECK_MEMBERS(_name, _list)                                                          \
	BUILD_ASSERT(sizeof(struct {Z_RPC_LIST_MEMBERS _list}) == sizeof(Z_RPC_STRUCT _list),      \
		     "The method " _name                                                           \
		     " must describe all members of a structure, in their order")

/** @endcond */

/**
 * @brief Describe the parameters of a method
 *
 * The method finds each parameter in the member with the same name. Describe all members, in the
 * order of the structure. The build finds a member that is missing, except a small one that fits
 * into the padding. Such a member is always 0.
 *
 * @param _struct The structure, for example struct target. Its size is up to
 *                @kconfig{CONFIG_RPC_DATA_SIZE}.
 * @param ... The parameters, each with RPC_PARAM(). A method can have 32 of them.
 */
#define RPC_PARAMS(_struct, ...) (Z_RPC_EACH, _struct, __VA_ARGS__)

/** @brief The method has no parameters. Its structure is struct rpc_none. */
#define RPC_NO_PARAMS (Z_RPC_NOTHING, struct rpc_none, _)

/**
 * @brief Describe a parameter in RPC_PARAMS()
 *
 * The build fails if the type is not possible, if a default is outside of the limits, or if the
 * limits do not fit into the type.
 *
 * @param _member The member of the structure. Its name is the name of the parameter.
 * @param _unit Unit, a string in UTF-8, or "" if there is no unit
 * @param _limits RPC_LIMITS(), RPC_LIMITS_FROM() or @ref RPC_NO_LIMITS
 * @param _default @ref RPC_REQUIRED, RPC_DEFAULT(), RPC_DEFAULT_FROM(),
 *                 RPC_DEFAULT_TEXT() or @ref RPC_DEFAULT_EMPTY
 * @param _help Help text, a string
 */
#define RPC_PARAM(_member, _unit, _limits, _default, _help)                                        \
	(_member, _unit, _limits, _default, _help)

/**
 * @brief Limits that are known in the build
 *
 * Both limits are allowed values. For a text or for bytes, they limit the length in bytes. A letter
 * outside of ASCII has 2 to 4 bytes in UTF-8.
 *
 * @param _min Smallest value
 * @param _max Largest value
 */
#define RPC_LIMITS(_min, _max) (Z_RPC_LIMITS_FIXED, _min, _max, NULL)

/**
 * @brief Limits that depend on the device
 *
 * The limits are a part of the description. Thus, the function must return the same values as long
 * as the device runs. The service compares a default value with these limits when it starts. For an
 * integer or a length, it rounds a limit with a fraction to the next possible value: 0.5 as the
 * smallest value becomes 1.
 *
 * @param _function Function without parameters that returns struct rpc_limits
 */
#define RPC_LIMITS_FROM(_function) (Z_RPC_LIMITS_FUNCTION, 0, 0, _function)

/**
 * @brief Only the type limits the value
 *
 * For a text in an array, the size of the array is a limit too.
 */
#define RPC_NO_LIMITS (Z_RPC_LIMITS_NONE, 0, 0, NULL)

/** @brief The client must send the parameter. */
#define RPC_REQUIRED (Z_RPC_DEFAULT_NONE, 0, NULL, NULL)

/**
 * @brief The value of a parameter that the client does not send
 *
 * @param _value A number, true or false
 */
#define RPC_DEFAULT(_value) (Z_RPC_DEFAULT_NUMBER, _value, NULL, NULL)

/**
 * @brief A default value that depends on the device
 *
 * It is a part of the description. Thus, the function must return the same value as long as the
 * device runs. The service compares it with the limits when it starts.
 *
 * @param _function Function without parameters that returns a double
 */
#define RPC_DEFAULT_FROM(_function) (Z_RPC_DEFAULT_FUNCTION, 0, NULL, _function)

/**
 * @brief The text of a parameter that the client does not send
 *
 * The service compares the length of the text with the limits when it starts.
 *
 * @param _text A string
 */
#define RPC_DEFAULT_TEXT(_text) (Z_RPC_DEFAULT_TEXT, 0, "" _text, NULL)

/** @brief A parameter with bytes or values is empty if the client does not send it. */
#define RPC_DEFAULT_EMPTY (Z_RPC_DEFAULT_EMPTY, 0, NULL, NULL)

/**
 * @brief Describe the result of a method
 *
 * The service sets the structure to 0 before the method runs. Describe all members in their order,
 * as in RPC_PARAMS().
 *
 * @param _struct The structure, for example struct state. Its size is up to
 *                @kconfig{CONFIG_RPC_DATA_SIZE}.
 * @param ... The fields, each with RPC_FIELD()
 */
#define RPC_RESULT(_struct, ...) (Z_RPC_EACH, _struct, __VA_ARGS__)

/** @brief The method has no result. Its structure is struct rpc_none. */
#define RPC_NO_RESULT (Z_RPC_NOTHING, struct rpc_none, _)

/**
 * @brief Describe a field in RPC_RESULT()
 *
 * @param _member The member of the structure. Its name is the name of the field.
 * @param _unit Unit, a string in UTF-8, or "" if there is no unit
 * @param _help Help text, a string
 */
#define RPC_FIELD(_member, _unit, _help) (_member, _unit, _help)

/**
 * @brief Define a method
 *
 * The function has this form, with the structures of @p _params and @p _result:
 *
 * @code{.c}
 * int function(struct rpc_call *call, const struct target *params, struct state *result);
 * @endcode
 *
 * It runs in the thread of the RPC service, and never at the same time as another method. All
 * parameters are complete and inside of their limits. The function must not wait: signs of life
 * and claims wait for it. If an action takes long, start it and return its number. Another method
 * then gives the result for this number.
 *
 * The function returns 0, or the value of rpc_fail(). A negative error code is possible too. The
 * service then selects the code of the message, and the text has only the number:
 * -EINVAL is @ref RPC_ERROR_BAD_PARAM, -ERANGE is @ref RPC_ERROR_OUT_OF_RANGE, -EBUSY is
 * @ref RPC_ERROR_BUSY, -ENOENT and -ESRCH are @ref RPC_ERROR_NOT_FOUND, -EPERM is
 * @ref RPC_ERROR_BAD_STATE, and all others are @ref RPC_ERROR_FAILED.
 *
 * @param _group Name of the group, see RPC_GROUP_DEFINE()
 * @param _name Name of the method. It must be a name in C without quotation marks.
 * @param _access @ref RPC_READS, @ref RPC_CONTROLS or @ref RPC_ALWAYS
 * @param _help Help text, a string
 * @param _function The function
 * @param _params RPC_PARAMS() or @ref RPC_NO_PARAMS
 * @param _result RPC_RESULT() or @ref RPC_NO_RESULT
 */
#define RPC_METHOD_DEFINE(_group, _name, _access, _help, _function, _params, _result)              \
	static const struct rpc_param rpc_params_##_group##__##_name[] = {                         \
		Z_RPC_LIST_PARAMS _params};                                                        \
	static const struct rpc_field rpc_fields_##_group##__##_name[] = {                         \
		Z_RPC_LIST_FIELDS _result};                                                        \
	/* A wrong structure in the function is an error here. */                                  \
	static int rpc_run_##_group##__##_name(struct rpc_call *call, const void *params,          \
					       void *result)                                       \
	{                                                                                          \
		const Z_RPC_STRUCT _params *typed_params = params;                                 \
		Z_RPC_STRUCT _result *typed_result = result;                                       \
                                                                                                   \
		return _function(call, typed_params, typed_result);                                \
	}                                                                                          \
	BUILD_ASSERT(sizeof("" _help) > 1, "The method " #_name " needs a help text");             \
	BUILD_ASSERT(ARRAY_SIZE(rpc_params_##_group##__##_name) <= 32,                             \
		     "The method " #_name " has more than 32 parameters");                         \
	BUILD_ASSERT(ARRAY_SIZE(rpc_fields_##_group##__##_name) <= 32,                             \
		     "The method " #_name " has more than 32 fields");                             \
	Z_RPC_CHECK_MEMBERS(#_name, _params);                                                      \
	Z_RPC_CHECK_MEMBERS(#_name, _result);                                                      \
	BUILD_ASSERT(sizeof(Z_RPC_STRUCT _params) <= CONFIG_RPC_DATA_SIZE &&                       \
			     sizeof(Z_RPC_STRUCT _result) <= CONFIG_RPC_DATA_SIZE,                 \
		     "A structure of the method " #_name " is larger than CONFIG_RPC_DATA_SIZE");  \
	const STRUCT_SECTION_ITERABLE(rpc_method, rpc_method_##_group##__##_name) = {              \
		.group = &rpc_group_##_group,                                                      \
		.name = #_name,                                                                    \
		.help = _help,                                                                     \
		.run = rpc_run_##_group##__##_name,                                                \
		.params = rpc_params_##_group##__##_name,                                          \
		.fields = rpc_fields_##_group##__##_name,                                          \
		.params_size = sizeof(Z_RPC_STRUCT _params),                                       \
		.result_size = sizeof(Z_RPC_STRUCT _result),                                       \
		.param_count = ARRAY_SIZE(rpc_params_##_group##__##_name),                         \
		.field_count = ARRAY_SIZE(rpc_fields_##_group##__##_name),                         \
		.access = _access,                                                                 \
	}

/** @} */

/**
 * @name Claims
 *
 * A service that needs the device for itself takes a claim, for example during a script. Then the
 * methods with @ref RPC_CONTROLS return @ref RPC_ERROR_BUSY with the reason of the claim, in all
 * groups except the own one. The client gets a message about each change.
 *
 * Claims do not exclude each other. Each one works until its own release. If two groups have a
 * claim, each one blocks the group of the other one too. The client sees the reason of the oldest
 * claim that blocks its call.
 *
 * A method that starts an action must take a claim before it returns. Otherwise another call can
 * run between the answer and the start of the action. If the action also has a claim, for example
 * because a script can start from the shell too, use two claims with the same group:
 *
 * - The first one is only for the start. The method takes it before it starts the script. If the
 *   start fails, the method releases it. This does not touch the claim of a script that runs.
 * - The second one is for the run. The listener of the script engine takes it when a script starts,
 *   then it releases the first one. At the end of the script, it releases the second one.
 * @{
 */

/** @brief A claim, see RPC_CLAIM_DEFINE() */
struct rpc_claim {
	/** @cond INTERNAL_HIDDEN */
	sys_snode_t node;
	const struct rpc_group *free;
	bool taken;
	char reason[CONFIG_RPC_REASON_SIZE];
	/** @endcond */
};

/**
 * @brief Define a claim
 *
 * @param _id Name of the C variable
 * @param _group Name of the own group. The claim does not block it.
 */
#define RPC_CLAIM_DEFINE(_id, _group)                                                              \
	static struct rpc_claim _id = {                                                            \
		.free = &rpc_group_##_group,                                                       \
	}

/**
 * @brief Define a claim that blocks all groups, for a service without a group
 *
 * @param _id Name of the C variable
 */
#define RPC_CLAIM_ALL_DEFINE(_id) static struct rpc_claim _id

/**
 * @brief Block the methods with @ref RPC_CONTROLS in all groups except the own one
 *
 * If a method or a listener runs, the function waits until it returned. No method that the claim
 * blocks starts after this. Thus, do not call this function while you have something for which a
 * method or a listener waits, for example a mutex. In a method and in a listener, the function does
 * not wait, because no other one can run then.
 *
 * If the claim is taken already, only the reason changes. The function must not run in an
 * interrupt.
 *
 * @param claim The claim
 * @param format Format of the reason, as for printf(), for example "script %s, run %u". The
 *               service keeps up to @kconfig{CONFIG_RPC_REASON_SIZE} bytes.
 */
void rpc_claim_take(struct rpc_claim *claim, const char *format, ...) __printf_like(2, 3);

/**
 * @brief Release a claim
 *
 * The function does not wait for a method. One release is always enough. It does nothing if the
 * claim is not taken. The function must not run in an interrupt.
 *
 * @param claim The claim
 */
void rpc_claim_release(struct rpc_claim *claim);

/**
 * @brief Ask if a claim blocks a group
 *
 * In a method and in a listener, no new claim can start. If the answer is false there, it stays
 * false until the method or the listener returns. The function must not run in an interrupt.
 *
 * @param group The group, see RPC_GROUP()
 *
 * @retval true Another service has a claim, for example because a script runs.
 * @retval false The methods of this group can run.
 */
bool rpc_claim_blocks(const struct rpc_group *group);

/** @} */

/**
 * @name Sessions
 *
 * A client has a session. The session continues if the connection breaks and the client comes back
 * in time. The time is @kconfig{CONFIG_RPC_ALIVE_INTERVAL_MS} multiplied by
 * @kconfig{CONFIG_RPC_ALIVE_MISSED}. It starts again when the service has handled a message of the
 * client. Time in which a method or a listener runs does not count, and the service handles all
 * waiting messages before it decides that a client is lost.
 * @{
 */

/** @brief How a session ended */
enum rpc_end {
	/**
	 * The client is lost: it sent no message in this time, with or without a connection. Or it
	 * started again and opened a new session on the same connection.
	 */
	RPC_END_LOST,
	/** The client said goodbye. */
	RPC_END_BYE,
};

/** @brief Function that the service calls at the end of a session, see RPC_LISTENER_DEFINE() */
struct rpc_listener {
	/** @cond INTERNAL_HIDDEN */
	void (*ended)(enum rpc_end end);
	/** @endcond */
};

/**
 * @brief Register a function for the end of sessions
 *
 * The service calls each function exactly once for each session, in the thread that also runs the
 * methods. Thus, no method runs at this time, and the next session starts after all functions
 * returned. If a client comes back in time, no function runs. The function must not wait.
 *
 * A service can use this to go to a safe state without a client. If a script runs, this is the task
 * of the script. No claim starts while the listeners run: rpc_claim_take() waits for them. So the
 * order is always clear:
 *
 * @code{.c}
 * static void client_gone(enum rpc_end end)
 * {
 *         // A script that starts now waits for its claim, and finds the heater off.
 *         if (!rpc_claim_blocks(RPC_GROUP(heater))) {
 *                 heater_off();
 *         }
 * }
 * RPC_LISTENER_DEFINE(heater_client_gone, client_gone);
 * @endcode
 *
 * @param _id Name of the C variable
 * @param _ended Function with the parameter enum rpc_end
 */
#define RPC_LISTENER_DEFINE(_id, _ended)                                                           \
	static const STRUCT_SECTION_ITERABLE(rpc_listener, _id) = {                                \
		.ended = _ended,                                                                   \
	}

/** @} */

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_RPC_RPC_H_ */
