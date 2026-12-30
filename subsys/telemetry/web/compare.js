/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

/*
 * The same event in two sections has the same source and text. If a text is there more than once,
 * the first one belongs to the first one, and so on. This is only certain if no event can be
 * missing before it. The start and the end of a script are always certain: each run has only one.
 *
 * Returns { key, text, a, b, uncertain }, where a or b can be missing.
 */
function pairEvents(a, b) {
	const pairs = new Map();
	const areScripts = a.name !== null && b.name !== null;

	for (const [side, section] of [["a", a], ["b", b]]) {
		const gaps = gapsOf(section);
		/* Without a script, nobody knows what was before the connection. */
		const canMiss = ({ time }) => section.name === null ||
					      gaps.some(({ since }) => since <= time);

		for (const [text, events] of collectEvents(section)) {
			events.forEach((event, i) => {
				const key = `${i + 1} ${text}`;
				const isOnlyOne = areScripts && (isScriptStart(event) || isScriptEnd(event));

				if (!pairs.has(key)) {
					pairs.set(key, { key, text: i > 0 ? `${text} (${i + 1})` : text,
							 uncertain: false });
				}

				const pair = pairs.get(key);

				pair[side] = event;
				pair.uncertain ||= !isOnlyOne && canMiss(event);
			});
		}
	}
	return [...pairs.values()];
}

/* The events of a section: for each text, all events in their order */
function collectEvents(section) {
	const texts = new Map();
	const events = eventsOf(section);
	const keyOf = ({ source, kind }) => `${source} ${kind}`;
	const withValue = new Set(section.run.events.filter(({ value }) => value !== null).map(keyOf));

	for (const event of events) {
		/* The number is different in each run. A state that loses its value is no event. */
		if (isScriptNumber(event) || (event.value === null &&
		    (withValue.has(keyOf(event)) || section.run.states.has(keyOf(event))))) {
			continue;
		}

		const text = exactEvent(event);

		if (!texts.has(text)) {
			texts.set(text, []);
		}
		texts.get(text).push(event);
	}
	return texts;
}

/*
 * Compare two sections. `key` is the event that gets the time 0 in both. Without it, this is the
 * start of each section. Only a certain pair can be this event.
 *
 * In the result, all times are in microseconds, `zeroA` and `zeroB` are times of the device, and
 * `rows` has the times relative to them. `key` is null if the default is used.
 */
function compareSections(a, b, key) {
	const pairs = pairEvents(a, b);
	const common = pairs.filter((pair) => pair.a && pair.b && !pair.uncertain)
			    .sort((left, right) => left.a.time - right.a.time);
	const align = common.find((pair) => pair.key === key);
	const zeroA = align ? align.a.time : a.zero;
	const zeroB = align ? align.b.time : b.zero;
	const rows = pairs.map((pair) => {
		const timeA = pair.a ? pair.a.time - zeroA : null;
		const timeB = pair.b ? pair.b.time - zeroB : null;
		const isPair = pair.a && pair.b && !pair.uncertain;

		return { text: pair.text, timeA, timeB, uncertain: pair.uncertain,
			 difference: isPair ? timeB - timeA : null };
	});

	rows.sort((left, right) => (left.timeA ?? left.timeB) - (right.timeA ?? right.timeB));

	const result = { a, b, common, rows, zeroA, zeroB, key: align ? key : null };

	return { ...result, notes: notesOf(result) };
}

/* What the user must know before trusting the table */
function notesOf({ a, b, common, rows, zeroA, zeroB }) {
	const notes = [];
	const isUncertain = rows.some(({ uncertain }) => uncertain);

	for (const [mark, section, zero] of [["A", a, zeroA], ["B", b, zeroB]]) {
		const title = `${mark} (${section.text})`;
		const at = (time) => `${formatTime((time - zero) / 1e6)} s`;

		const gaps = Map.groupBy(gapsOf(section), ({ kind }) => kind);
		const range = ({ first, last }) => first === last ? `at ${at(first)}` :
								    `from ${at(first)} to ${at(last)}`;

		for (const { last } of gaps.get("early") ?? []) {
			notes.push(`${title}: the page connected at ${at(last)}, after the start of the ` +
				   `script. Earlier events are missing.`);
		}
		/* Many losses must not hide the table: one note for all of them. */
		for (const [kind, text] of [["break", "no connection"], ["lost", "lost events"]]) {
			const all = gaps.get(kind) ?? [];
			const count = kind === "break" ? all.length :
							 all.reduce((sum, gap) => sum + gap.count, 0);

			if (all.length > 0) {
				notes.push(`${title}: ${text} ${range(all[0])}` +
					   `${all.length > 1 ? ` and ${all.length - 1} more times` : ""}. ` +
					   (kind === "break" ? "Events can be missing." :
							       `${count} events are missing.`));
			}
		}
		if (section.name !== null && section.result === null) {
			notes.push(`${title}: the end of the script is not in the data.`);
		} else if (section.name !== null && section.result !== SCRIPT_DONE) {
			notes.push(`${title}: the script ended with "${section.result}".`);
		}
		if (section.name === null) {
			notes.push(`${title}: this is not a run of a script. Nobody knows the events before ` +
				   `the connection, so no pair is certain.`);
		}
	}
	if (a.name !== null && b.name !== null && a.name !== b.name) {
		notes.push(`The scripts have different names: "${a.name}" and "${b.name}".`);
	}
	if (common.length === 0) {
		notes.push("The runs have no common event that is certain. Each one has the time 0 at its start.");
	}
	if (isUncertain) {
		notes.push("? = Events can be missing before this one. The two times can belong to " +
			   "different events.");
	}
	return notes;
}

/*
 * The newest runs with the same name, complete ones first. Without them, the newest of each. A
 * script is always better than the prompt.
 */
function choosePair(allA, allB) {
	const areScripts = (a, b) => !a.isPrompt && !b.isPrompt;
	const isSame = (a, b) => a.name === b.name;
	const areComplete = (a, b) => isSame(a, b) && isComplete(a) && isComplete(b);
	const rules = [
		(a, b) => areScripts(a, b) && areComplete(a, b),
		(a, b) => areScripts(a, b) && isSame(a, b),
		areScripts,
		areComplete,
		isSame,
		() => true,
	];

	for (const rule of rules) {
		for (const a of allA.toReversed()) {
			const b = allB.findLast((one) => rule(a, one));

			if (b) {
				return [a, b];
			}
		}
	}
	return null;
}

/* The table of the events with its notes. The page shows only the first events. */
function makeComparisonCsv({ rows, notes }, decimalComma) {
	const format = csvFormat(decimalComma);
	const seconds = (time) => time === null ? "" : format.seconds(time);
	const noteOf = ({ uncertain, timeA, timeB }) => {
		const parts = [
			...(uncertain ? ["uncertain"] : []),
			...(timeA === null ? ["not in A"] : []),
			...(timeB === null ? ["not in B"] : []),
		];

		return parts.length ? format.text(parts.join(", ")) : "";
	};

	return format.file([
		["event", "A (s)", "B (s)", "B - A (s)", "note"].map(format.text),
		...rows.map((row) => [format.text(row.text), seconds(row.timeA), seconds(row.timeB),
				      seconds(row.difference), noteOf(row)]),
		...notes.map((note) => [format.text(note), "", "", "", ""]),
	]);
}
