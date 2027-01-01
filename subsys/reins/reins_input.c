/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Turns input events into actions, as the devicetree says. The events come from
 * other threads or from interrupts, so the actions wait in a queue for the UI
 * thread.
 *
 * All input devices are equal here: they report keys, relative axes or absolute
 * axes, and the devicetree gives an action to each of them.
 */

#define DT_DRV_COMPAT bridle_reins_actions

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/spinlock.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/action.h>
#include <bridle/reins/backend.h>

#include "reins_internal.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

/* Codes of one kind, and their actions. An axis has two, for its two directions. */
struct code_list {
	const uint16_t *codes;
	const reins_action_t *actions;
	uint16_t count;
};

/* One node in the devicetree */
struct mapping {
	const char *name;
	struct code_list keys;
	struct code_list rel;
	struct code_list abs;
	/* One entry for each absolute axis */
	const int32_t *abs_low;
	const int32_t *abs_high;
	/* The direction that has triggered its action: -1, 1, or 0 near the center */
	int8_t *abs_side;
};

static atomic_t started;

/*
 * Queue
 */

static struct k_spinlock lock;
static reins_action_t waiting[CONFIG_REINS_INPUT_QUEUE_SIZE];
static size_t waiting_count;

static void work_handler(struct k_work *work);
static K_WORK_DEFINE(work, work_handler);

/* The user can easily repeat these, but notices if one of the others is lost. */
static bool is_movement(reins_action_t action)
{
	return IN_RANGE(action, REINS_ACTION_PREVIOUS, REINS_ACTION_NEXT) ||
	       IN_RANGE(action, REINS_ACTION_UP, REINS_ACTION_RIGHT);
}

static reins_action_t remove_at(size_t index)
{
	reins_action_t action = waiting[index];

	waiting_count--;
	memmove(&waiting[index], &waiting[index + 1], (waiting_count - index) * sizeof(waiting[0]));

	return action;
}

/* If the queue is full, any other action takes the place of the last movement. */
static bool make_room(reins_action_t action)
{
	if (is_movement(action)) {
		return false;
	}

	for (size_t i = waiting_count; i > 0; i--) {
		if (is_movement(waiting[i - 1])) {
			(void)remove_at(i - 1);
			return true;
		}
	}

	return false;
}

/* Returns false if an action was dropped, this one or a waiting one. */
static bool put(reins_action_t action)
{
	bool dropped = false;

	K_SPINLOCK(&lock) {
		if (waiting_count == ARRAY_SIZE(waiting)) {
			dropped = true;
			if (!make_room(action)) {
				K_SPINLOCK_BREAK;
			}
		}
		waiting[waiting_count++] = action;
	}

	return !dropped;
}

/*
 * Only one action at a time. If it opens another page, the next action waits for the
 * page change, so that it reaches the new page. The core wakes this queue after it.
 */
static void handle_next(void)
{
	reins_action_t action = 0;
	bool found = false;
	bool more = false;

	if (reins_core_page_change_first()) {
		return;
	}

	K_SPINLOCK(&lock) {
		if (waiting_count > 0) {
			found = true;
			action = remove_at(0);
			more = waiting_count > 0;
		}
	}

	if (!found) {
		return;
	}

	reins_core_trigger(action);

	if (more) {
		k_work_submit_to_queue(reins_backend.work_queue(), &work);
	}
}

static void work_handler(struct k_work *item)
{
	ARG_UNUSED(item);

	reins_ui_lock();
	handle_next();
	reins_ui_unlock();
}

void reins_input_flush(void)
{
	K_SPINLOCK(&lock) {
		waiting_count = 0;
	}
}

void reins_input_wake(void)
{
	k_work_submit_to_queue(reins_backend.work_queue(), &work);
}

static void pass_on(reins_action_t action, uint32_t steps)
{
	uint32_t dropped = 0;

	for (uint32_t i = 0; i < steps; i++) {
		if (!put(action)) {
			dropped++;
		}
	}
	if (dropped > 0) {
		LOG_WRN("Too many actions, %u dropped", dropped);
	}

	reins_input_wake();
}

/*
 * Events
 */

/* Returns the position of the code, or -1. */
static int find(const struct code_list *list, uint16_t code)
{
	for (uint16_t i = 0; i < list->count; i++) {
		if (list->codes[i] == code) {
			return i;
		}
	}

	return -1;
}

static void key_event(const struct mapping *mapping, const struct input_event *event)
{
	int index = find(&mapping->keys, event->code);

	/* The action belongs to the press, not to the release. */
	if (index < 0 || event->value == 0) {
		return;
	}

	pass_on(mapping->keys.actions[index], 1);
}

static void rel_event(const struct mapping *mapping, const struct input_event *event)
{
	int index = find(&mapping->rel, event->code);
	bool positive = event->value > 0;
	uint32_t steps = positive ? (uint32_t)event->value : 0U - (uint32_t)event->value;

	if (index < 0 || steps == 0) {
		return;
	}

	/* More steps than this cannot wait, so do not even try. */
	pass_on(mapping->rel.actions[2 * index + (positive ? 1 : 0)],
		MIN(steps, ARRAY_SIZE(waiting)));
}

/*
 * The axis reports its position again and again. It triggers an action once, and
 * then has to return to the middle half between the two limits. Otherwise noise
 * at a limit would trigger more actions.
 */
static void abs_event(const struct mapping *mapping, const struct input_event *event)
{
	int index = find(&mapping->abs, event->code);
	int32_t low;
	int32_t high;
	int32_t margin;
	int8_t side;

	if (index < 0) {
		return;
	}

	low = mapping->abs_low[index];
	high = mapping->abs_high[index];
	margin = (high - low) / 4;

	if (event->value <= low) {
		side = -1;
	} else if (event->value >= high) {
		side = 1;
	} else if (event->value >= low + margin && event->value <= high - margin) {
		side = 0;
	} else {
		return;
	}

	if (side == mapping->abs_side[index]) {
		return;
	}

	mapping->abs_side[index] = side;
	if (side != 0) {
		pass_on(mapping->abs.actions[2 * index + (side > 0 ? 1 : 0)], 1);
	}
}

static void input_event(struct input_event *event, void *user_data)
{
	const struct mapping *mapping = user_data;

	if (atomic_get(&started) == 0) {
		return;
	}

	switch (event->type) {
	case INPUT_EV_KEY:
		key_event(mapping, event);
		break;
	case INPUT_EV_REL:
		rel_event(mapping, event);
		break;
	case INPUT_EV_ABS:
		abs_event(mapping, event);
		break;
	default:
		break;
	}
}

/*
 * Devicetree
 */

/* Codes in the range of Reins that do not exist */
#define CHECK_ACTION(_node, _prop, _idx)                                                           \
	BUILD_ASSERT(IN_RANGE(DT_PROP_BY_IDX(_node, _prop, _idx), REINS_ACTION_PREVIOUS,           \
			      REINS_ACTION_RIGHT) ||                                               \
			     IN_RANGE(DT_PROP_BY_IDX(_node, _prop, _idx), REINS_ACTION_PRODUCT,    \
				      UINT16_MAX),                                                 \
		     "Unknown action in devicetree node " DT_NODE_PATH(_node));

#define CHECK_ACTIONS(_node, _prop)                                                                \
	IF_ENABLED(DT_NODE_HAS_PROP(_node, _prop),                                                 \
		   (DT_FOREACH_PROP_ELEM(_node, _prop, CHECK_ACTION)))

#define CHECK_COUNT(_node, _codes, _prop, _factor, _text)                                          \
	BUILD_ASSERT((_factor) * DT_PROP_LEN_OR(_node, _codes, 0) ==                               \
			     DT_PROP_LEN_OR(_node, _prop, 0),                                      \
		     _text " in devicetree node " DT_NODE_PATH(_node));

#define CHECK_LIMIT(_node, _prop, _idx)                                                            \
	BUILD_ASSERT((int32_t)DT_PROP_BY_IDX(_node, abs_low, _idx) <                               \
			     (int32_t)DT_PROP_BY_IDX(_node, abs_high, _idx),                       \
		     "abs-low is not below abs-high in devicetree node " DT_NODE_PATH(_node));

#define CHECK_LIMITS(_node)                                                                        \
	IF_ENABLED(DT_NODE_HAS_PROP(_node, abs_low),                                               \
		   (DT_FOREACH_PROP_ELEM(_node, abs_low, CHECK_LIMIT)))

/*
 * A disabled device would mean all devices. Absolute axes need a device in any case,
 * because touch panels report their position on such axes, too.
 */
#define CHECK_INPUT(_node)                                                                         \
	IF_ENABLED(DT_NODE_HAS_PROP(_node, input),                                                 \
		   (BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(DT_PHANDLE(_node, input)),                \
				 "The input device is disabled, but used in devicetree node "      \
				 DT_NODE_PATH(_node));))

#define CHECK_NODE(_node)                                                                          \
	CHECK_INPUT(_node)                                                                         \
	BUILD_ASSERT(!DT_NODE_HAS_PROP(_node, abs_codes) || DT_NODE_HAS_PROP(_node, input),        \
		     "abs-codes needs input in devicetree node " DT_NODE_PATH(_node));             \
	CHECK_COUNT(_node, key_codes, key_actions, 1, "Each key code needs one action")            \
	CHECK_COUNT(_node, rel_codes, rel_actions, 2, "Each relative axis needs two actions")      \
	CHECK_COUNT(_node, abs_codes, abs_actions, 2, "Each absolute axis needs two actions")      \
	CHECK_COUNT(_node, abs_codes, abs_low, 1, "Each absolute axis needs abs-low")              \
	CHECK_COUNT(_node, abs_codes, abs_high, 1, "Each absolute axis needs abs-high")            \
	CHECK_ACTIONS(_node, key_actions)                                                          \
	CHECK_ACTIONS(_node, rel_actions)                                                          \
	CHECK_ACTIONS(_node, abs_actions)                                                          \
	CHECK_LIMITS(_node)

/* The devicetree has only unsigned numbers. */
#define SIGNED(_node, _prop, _idx) (int32_t)DT_PROP_BY_IDX(_node, _prop, _idx)

#define LIMITS(_inst, _prop)                                                                       \
	{COND_CODE_1(DT_INST_NODE_HAS_PROP(_inst, _prop),                                          \
		     (DT_INST_FOREACH_PROP_ELEM_SEP(_inst, _prop, SIGNED, (,))), (0))}

#define LIST(_inst, _kind)                                                                         \
	{                                                                                          \
		.codes = _kind##_codes_##_inst,                                                    \
		.actions = _kind##_actions_##_inst,                                                \
		.count = DT_INST_PROP_LEN_OR(_inst, _kind##_codes, 0),                             \
	}

#define LIST_DEFINE(_inst, _kind)                                                                  \
	static const uint16_t _kind##_codes_##_inst[] =                                            \
		DT_INST_PROP_OR(_inst, _kind##_codes, {0});                                        \
	static const reins_action_t _kind##_actions_##_inst[] =                                    \
		DT_INST_PROP_OR(_inst, _kind##_actions, {0});

#define MAPPING_DEFINE(_inst)                                                                      \
	CHECK_NODE(DT_DRV_INST(_inst))                                                             \
	LIST_DEFINE(_inst, key)                                                                    \
	LIST_DEFINE(_inst, rel)                                                                    \
	LIST_DEFINE(_inst, abs)                                                                    \
	static const int32_t abs_low_##_inst[] = LIMITS(_inst, abs_low);                           \
	static const int32_t abs_high_##_inst[] = LIMITS(_inst, abs_high);                         \
	static int8_t abs_side_##_inst[ARRAY_SIZE(abs_codes_##_inst)];                             \
	static const struct mapping mapping_##_inst = {                                            \
		.name = DT_NODE_FULL_NAME(DT_DRV_INST(_inst)),                                     \
		.keys = LIST(_inst, key),                                                          \
		.rel = LIST(_inst, rel),                                                           \
		.abs = LIST(_inst, abs),                                                           \
		.abs_low = abs_low_##_inst,                                                        \
		.abs_high = abs_high_##_inst,                                                      \
		.abs_side = abs_side_##_inst,                                                      \
	};                                                                                         \
	INPUT_CALLBACK_DEFINE_NAMED(DEVICE_DT_GET_OR_NULL(DT_INST_PHANDLE(_inst, input)),          \
				    input_event, (void *)&mapping_##_inst, reins_input_##_inst);

DT_INST_FOREACH_STATUS_OKAY(MAPPING_DEFINE)

#define MAPPING_POINTER(_inst) &mapping_##_inst,

static const struct mapping *const mappings[] = {DT_INST_FOREACH_STATUS_OKAY(MAPPING_POINTER)};

/* Neither of these keeps the rest from working, so they are only warnings. */
static void check_list(const char *name, const struct code_list *list, uint16_t per_code)
{
	for (uint16_t i = 0; i < list->count * per_code; i++) {
		if (reins_action_name(list->actions[i]) == NULL) {
			LOG_WRN("%s: action 0x%04x is not defined in this image", name,
				list->actions[i]);
		}
	}

	for (uint16_t i = 0; i < list->count; i++) {
		if (find(list, list->codes[i]) != i) {
			LOG_WRN("%s: code %u is there twice, only the first one works", name,
				list->codes[i]);
		}
	}
}

static bool has_action(const struct code_list *list, uint16_t per_code, reins_action_t action)
{
	for (uint16_t i = 0; i < list->count * per_code; i++) {
		if (list->actions[i] == action) {
			return true;
		}
	}

	return false;
}

bool reins_input_offers(reins_action_t action)
{
	ARRAY_FOR_EACH(mappings, i) {
		if (has_action(&mappings[i]->keys, 1, action) ||
		    has_action(&mappings[i]->rel, 2, action) ||
		    has_action(&mappings[i]->abs, 2, action)) {
			return true;
		}
	}

	return false;
}

void reins_input_start(void)
{
	ARRAY_FOR_EACH(mappings, i) {
		check_list(mappings[i]->name, &mappings[i]->keys, 1);
		check_list(mappings[i]->name, &mappings[i]->rel, 2);
		check_list(mappings[i]->name, &mappings[i]->abs, 2);
	}

	atomic_set(&started, 1);
}
