/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

/*
 * The data between two starts of the device, built from the messages of the telemetry. This part
 * does not know the page, so a page can hold more than one run.
 *
 * All times are microseconds since the start of the device, except `time` of a group: it is in
 * seconds, as the plots need it.
 */
const TELEMETRY_VERSION = 1;
/* An event can get its time before the hello, but arrive after it. */
const HELLO_TOLERANCE = 100000;

const RAW_READERS = {
	i16: { size: 2, read: (view, pos) => view.getInt16(pos, true) },
	i32: { size: 4, read: (view, pos) => view.getInt32(pos, true) },
	f32: { size: 4, read: (view, pos) => view.getFloat32(pos, true) },
};

/* The position after the CBOR item at pos. cbor-x does not tell it. */
function itemEnd(bytes, pos) {
	const need = (end) => {
		if (end > bytes.length) {
			throw new RangeError("The item is not complete.");
		}
		return end;
	};
	const first = bytes[need(pos + 1) - 1];
	const major = first >> 5;
	const info = first & 0x1f;
	const isEnd = () => bytes[need(pos + 1) - 1] === 0xff;
	let length = info;

	pos++;
	if (info === 31) {
		/* Without a length: the items continue until a "break" byte. */
		while (!isEnd()) {
			pos = itemEnd(bytes, pos);
		}
		return pos + 1;
	}
	if (info >= 24) {
		const size = 1 << (info - 24);

		need(pos + size);
		length = 0;
		for (let i = 0; i < size; i++) {
			length = length * 256 + bytes[pos + i];
		}
		pos += size;
	}
	switch (major) {
	case 2:	/* bytes */
	case 3:	/* text */
		return need(pos + length);
	case 4:	/* array */
	case 5:	/* map */
		for (let i = 0; i < length * (major === 5 ? 2 : 1); i++) {
			pos = itemEnd(bytes, pos);
		}
		return pos;
	case 6:	/* tag */
		return itemEnd(bytes, pos);
	default:
		return pos;
	}
}

/* The shortest text of a number. A float32 such as 0.1 is not 0.10000000149011612 then. */
function shortText(value) {
	if (Number.isInteger(value) || Math.fround(value) !== value) {
		return String(value);
	}
	for (let digits = 1; digits < 9; digits++) {
		const short = Number(value.toPrecision(digits));

		if (Math.fround(short) === value) {
			return String(short);
		}
	}
	return String(Number(value.toPrecision(9)));
}

/* The page understands the hello message, but it cannot use it. */
class HelloError extends Error {}

function toTime(value) {
	if (typeof value !== "number" && typeof value !== "bigint") {
		throw new TypeError("A message has no valid time.");
	}
	return Number(value);
}

class Run {
	constructor() {
		this.device = "";
		this.groups = [];
		this.events = [];	/* { time, source, kind, value }, sorted by time */
		this.states = new Map();	/* the newest event of each state */
		this.initial = [];	/* the states at the start of the run */
		this.withValue = new Set();	/* the events that had a value */
		this.losses = [];	/* { first, last, group, count }, group null: events */
		this.breaks = [];	/* { first, last }: no connection in this time */
		this.messages = [];	/* all messages, unchanged */
		this.problems = new Set();
		this.start = null;
		this.end = 0;
		this.connected = 0;	/* the time of the last hello */
	}

	/* A message can start a new run or continue this one. Only a hello can start one. */
	continuedBy(hello) {
		return this.start === null ||
		       (hello.device === this.device && Number(hello.now) >= this.end &&
			JSON.stringify(hello.groups) === this.layout);
	}

	add(bytes) {
		const message = CBOR.decode(bytes);

		if (this.start === null && message?.[0] !== 0) {
			throw new Error("The data does not start with a hello message.");
		}
		if (!Array.isArray(message)) {
			throw new Error("This is not a message of the telemetry.");
		}
		switch (message[0]) {
		case 0:
			this.addHello(message[1]);
			break;
		case 1:
			this.addBlock(...message.slice(1));
			break;
		case 2:
			this.addEvent(...message.slice(1));
			break;
		case 3:
			this.addLoss(...message.slice(1));
			break;
		default:
			/* A later version can have more messages. */
			this.problems.add(`Message ${message[0]} is unknown.`);
		}
		this.messages.push(bytes);
	}

	addHello(hello) {
		const now = toTime(hello.now);

		if (hello.version !== TELEMETRY_VERSION) {
			throw new HelloError(
				`The device sends version ${hello.version} of the telemetry. ` +
				`This page can read version ${TELEMETRY_VERSION}.`);
		}
		for (const { name, channels } of hello.groups) {
			if (channels.length === 0) {
				throw new HelloError(`The group "${name}" has no channels.`);
			}
		}
		if (this.start === null) {
			this.start = now;
			this.device = hello.device;
			this.layout = JSON.stringify(hello.groups);
			this.groups = hello.groups.map((group) => ({
				...group,
				channels: group.channels.map((channel) => ({
					...channel,
					scale: Number(shortText(channel.scale)),
					offset: Number(shortText(channel.offset)),
				})),
				time: [],
				values: group.channels.map(() => []),
				last: null,	/* time of the newest sample */
				lost: null,	/* time of lost data after the newest sample */
			}));
		} else {
			this.breaks.push({ first: this.end, last: now });
		}
		this.connected = now;
		for (const [, time, source, kind, value] of hello.states) {
			this.addState({ time: toTime(time), source, kind, value });
		}
		this.end = Math.max(this.end, now);
	}

	/* A state that is older than the connection */
	addState(event) {
		const before = this.breaks.at(-1)?.first;

		if (before === undefined) {
			this.initial.push(event);
		}
		/* A change while there was no connection belongs to the events. */
		if (event.time > before && event.value !== null) {
			this.insertEvent(event);
		}
		this.states.set(`${event.source} ${event.kind}`, event);
	}

	addBlock(id, time, period, encoding, data) {
		const group = this.groups[id];
		const raw = group && RAW_READERS[group.type];

		if (!group) {
			this.problems.add("A block of an unknown group is not shown.");
			return;
		}
		if (!raw || encoding !== 0) {
			this.problems.add(`A block of group ${group.name} is not shown: ` +
					  `type or encoding is unknown.`);
			return;
		}

		const view = new DataView(data.buffer, data.byteOffset, data.byteLength);
		const width = group.channels.length;
		const count = Math.floor(data.byteLength / (raw.size * width));

		time = toTime(time);
		period = toTime(period);

		/*
		 * A new block is not always a gap: a source can be a little slower than its
		 * period. An empty row interrupts the curves.
		 */
		const lost = group.lost !== null && time > group.lost;

		if (group.last !== null && (lost || time - group.last > 1.5 * group.period)) {
			this.interrupt(group, group.time.length, (group.last + time) / 2e6);
		}
		if (lost) {
			group.lost = null;
		}

		for (let row = 0, pos = 0; row < count; row++) {
			let at = time + row * period;

			/* The plots need times that increase. */
			if (group.last !== null && at <= group.last) {
				at = group.last + 1;
			}
			group.time.push(at / 1e6);
			group.last = at;
			for (let i = 0; i < width; i++, pos += raw.size) {
				const { scale, offset } = group.channels[i];

				group.values[i].push(raw.read(view, pos) * scale + offset);
			}
		}
		this.end = Math.max(this.end, group.last ?? 0);
	}

	interrupt(group, row, seconds) {
		group.time.splice(row, 0, seconds);
		group.values.forEach((values) => values.splice(row, 0, null));
	}

	addEvent(time, source, kind, value) {
		const event = { time: toTime(time), source, kind, value };
		const key = `${source} ${kind}`;

		/*
		 * States that do not fit into the hello follow it with their old times. Nothing else
		 * can be older, because without a reader the device keeps no events. A state that was
		 * never set has no value and the time 0.
		 */
		if (event.time < this.connected - HELLO_TOLERANCE ||
		    (event.time === 0 && value === null)) {
			this.addState(event);
			return;
		}
		if (this.states.has(key)) {
			this.states.set(key, event);
		}
		/*
		 * A state without a value is only a reset, also if the hello did not contain the
		 * state. Any other event can have no value.
		 */
		if (value !== null || !(this.states.has(key) || this.withValue.has(key))) {
			this.insertEvent(event);
		}
		if (value !== null) {
			this.withValue.add(key);
		}
		this.end = Math.max(this.end, event.time);
	}

	insertEvent(event) {
		let pos = this.events.length;

		while (pos > 0 && this.events[pos - 1].time > event.time) {
			pos--;
		}
		this.events.splice(pos, 0, event);
	}

	addLoss(first, last, number, count) {
		const loss = { first: toTime(first), last: toTime(last), group: number,
			       count: Number(count) };
		const group = this.groups[number];

		this.losses.push(loss);
		this.end = Math.max(this.end, loss.last);
		if (!group || group.last === null) {
			return;
		}
		if (loss.first >= group.last) {
			group.lost = loss.first;
			return;
		}

		/* The block after the loss is already here. */
		const seconds = loss.first / 1e6;
		const row = group.time.findLastIndex((time) => time < seconds) + 1;

		if (row > 0 && group.values[0][row - 1] !== null && group.values[0][row] !== null) {
			this.interrupt(group, row, seconds);
		}
	}
}
