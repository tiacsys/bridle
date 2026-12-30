/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

/*
 * A section is a part of a Run: all of it, or one run of a script.
 *
 *   { run, name, isPrompt, number, zero, first, last, result, ended }
 *
 * All times are in microseconds. `zero` is the start of the script. `result` is the text that the
 * script engine reports at the time `ended`, or null if this event is not there. Only this file
 * knows the names of the events of a script. `isPrompt` says that it was the prompt, not a script.
 */
const SCRIPT = "script";
const SCRIPT_START = ["start", "prompt"];
const SCRIPT_NUMBER = "run";
const SCRIPT_END = "end";
const SCRIPT_DONE = "done";

function isScriptStart({ source, kind, value }) {
	return source === SCRIPT && SCRIPT_START.includes(kind) && value !== null;
}

function isScriptNumber({ source, kind }) {
	return source === SCRIPT && kind === SCRIPT_NUMBER;
}

function isScriptEnd({ source, kind, value }) {
	return source === SCRIPT && kind === SCRIPT_END && value !== null;
}

/* All data of a run. Its name is null. */
function wholeSection(run) {
	const starts = run.groups.filter(({ time }) => time.length > 0)
				 .map(({ time }) => Math.round(time[0] * 1e6));

	/* A block can start before the connection. */
	const first = Math.min(run.start, run.events[0]?.time ?? run.start, ...starts);

	return { run, name: null, isPrompt: false, number: null, zero: run.start, first, last: run.end,
		 result: null, ended: null };
}

/* The runs of scripts. Each one lasts until the next one starts. */
function scriptSections(run) {
	const sections = [];
	const add = (start, events) => {
		const before = sections.at(-1);
		const name = String(start.value);

		/* The start can be in the hello and follow it as an event. */
		if (before?.zero === start.time && before.name === name) {
			return;
		}

		/* The device reports the number at the same time as the start. */
		const number = events.find((event) => isScriptNumber(event) &&
						      event.time === start.time);

		if (before) {
			before.last = start.time - 1;
		}
		sections.push({ run, name, isPrompt: start.kind === "prompt", number: number?.value ?? null, zero: start.time,
				first: start.time, last: run.end, result: null, ended: null });
	};

	/* The script can be older than the connection. */
	const running = run.initial.find(isScriptStart);

	if (running) {
		add(running, run.initial);
	}
	run.events.filter(isScriptStart).forEach((start) => add(start, run.events));
	for (const { time, value } of run.events.filter(isScriptEnd)) {
		const section = sections.findLast(({ first }) => first <= time);

		if (section) {
			section.result = String(value);
			section.ended = time;
		}
	}
	return sections;
}

function eventsOf({ run, first, last }) {
	return run.events.filter(({ time }) => time >= first && time <= last);
}

/*
 * The times in which events of a section can be missing: { first, last, since, count, kind }, where
 * kind is "early" (before the connection), "break" or "lost". An event after `since` can be a later
 * one than it seems. A device sends some events a little late, so a break can also take events from
 * the time before it.
 */
function gapsOf({ run, name, zero, first, last }) {
	const isInside = (gap) => gap.last >= first && gap.first <= last;
	const early = name !== null && zero < run.start ?
		      [{ first: zero, last: run.start, since: zero, kind: "early" }] : [];

	return [
		...early,
		...run.breaks.filter(isInside).map((gap) => (
			{ ...gap, since: gap.first - HELLO_TOLERANCE, kind: "break" })),
		...run.losses.filter((loss) => loss.group === null && isInside(loss))
			     .map((loss) => ({ ...loss, since: loss.first, kind: "lost" })),
	].sort((left, right) => left.first - right.first);
}

/* The script ended as it should, and no event is missing before its end. */
function isComplete(section) {
	return section.result === SCRIPT_DONE &&
	       !gapsOf(section).some(({ first }) => first < section.ended);
}

/* What the user must know about a run of a script, or an empty text */
function statusOf(section, isRunning) {
	if (section.name === null) {
		return "";
	}
	if (section.result === null) {
		return isRunning ? "running" : "not complete";
	}
	if (section.result !== SCRIPT_DONE) {
		return section.result;
	}
	return isComplete(section) ? "" : "not complete";
}
