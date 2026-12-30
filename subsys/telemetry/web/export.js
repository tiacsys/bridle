/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

/* The language of the browser is a good guess for the spreadsheet. */
function usesDecimalComma() {
	return new Intl.NumberFormat().format(1.5).includes(",");
}

/*
 * How to write numbers, texts and lines. With a decimal comma, a semicolon separates the cells:
 * spreadsheets expect it.
 */
function csvFormat(decimalComma) {
	const number = (text) => decimalComma ? text.replace(".", ",") : text;

	return {
		number,
		seconds: (time) => number((time / 1e6).toFixed(6)),
		text: (text) => {
			/* A text of the device must not become a formula. */
			const safe = /^[=+\-@\t\r]/.test(text) ? `'${text}` : text;

			return `"${safe.replaceAll('"', '""')}"`;
		},
		/* The mark at the begin tells a spreadsheet that the text is UTF-8. */
		file: (lines) => `\ufeff${lines.map((cells) =>
			cells.join(decimalComma ? ";" : ",")).join("\r\n")}\r\n`,
	};
}

/* The number of digits after the decimal point */
function decimalPlaces(value) {
	const [digits, exponent] = value.toExponential().split("e");

	return Math.max(0, (digits.split(".")[1] ?? "").length - Number(exponent));
}

/*
 * The sum of two numbers without the noise of the calculation. A number of the page has 15 exact
 * digits.
 */
function exactSum(one, two) {
	const places = Math.min(100, Math.max(decimalPlaces(one), decimalPlaces(two)));

	return Number(Number((one + two).toFixed(places)).toPrecision(15));
}

/* A function that returns the text of a sample: calculated from the shortest texts of all numbers */
function sampleText(type, { scale, offset }) {
	return (value) => {
		const raw = (value - offset) / scale;

		if (!Number.isFinite(raw)) {
			return String(value);
		}

		const sent = type === "f32" ? Number(shortText(Math.fround(raw))) : Math.round(raw);

		return String(exactSum(Number((sent * scale).toPrecision(15)), offset));
	};
}

/* How many lines the table has at most */
function countLines(section) {
	const { run, first, last } = section;

	return eventsOf(section).length + run.groups.reduce((sum, { time }) =>
		sum + time.filter((at) => at >= first / 1e6 && at <= last / 1e6).length, 0);
}

/*
 * One line for each time, one column for each channel, and the events and the lost data in the
 * last columns. The groups have different rates, so many cells are empty. A spreadsheet can still
 * draw each column over the time.
 */
function makeCsv(section, decimalComma) {
	const { run, zero, first, last } = section;
	const format = csvFormat(decimalComma);
	const titles = ["time (s)", "time in the run (s)"];
	const lines = new Map();
	const lineAt = (time) => {
		if (!lines.has(time)) {
			lines.set(time, []);
		}
		return lines.get(time);
	};

	for (const { name: groupName, type, channels, time, values } of run.groups) {
		const column = titles.length;
		const texts = channels.map((channel) => sampleText(type, channel));

		for (const { name, unit } of channels) {
			titles.push(`${groupName} ${name}${unit ? ` (${unit})` : ""}`);
		}
		time.forEach((seconds, row) => {
			const at = Math.round(seconds * 1e6);

			/* An empty row is only for the plots. */
			if (at < first || at > last || values[0][row] === null) {
				return;
			}

			const line = lineAt(at);

			values.forEach((all, i) => {
				line[column + i] = Number.isFinite(all[row]) ?
						   format.number(texts[i](all[row])) : "";
			});
		});
	}

	const eventColumn = titles.length;
	const lostColumn = eventColumn + 1;
	const addText = (time, column, text) => {
		const line = lineAt(time);

		line[column] = line[column] ? `${line[column]}, ${text}` : text;
	};

	titles.push("events", "lost");
	for (const event of eventsOf(section)) {
		addText(event.time, eventColumn, exactEvent(event));
	}
	for (const { first: from, last: to, group, count } of run.losses) {
		if (to >= first && from <= last) {
			const name = group === null ? "events" : `samples of ${run.groups[group]?.name}`;

			addText(Math.max(from, first), lostColumn,
				`${count} ${name} until ${format.seconds(to)} s`);
		}
	}
	for (const { first: from, last: to } of run.breaks) {
		if (to >= first && from <= last) {
			addText(Math.max(from, first), lostColumn,
				`no connection until ${format.seconds(to)} s`);
		}
	}

	const rows = [...lines].sort(([left], [right]) => left - right).map(([time, line]) => {
		line[0] = format.seconds(time);
		line[1] = format.seconds(time - zero);
		for (const column of [eventColumn, lostColumn]) {
			if (line[column]) {
				line[column] = format.text(line[column]);
			}
		}
		return Array.from(titles, (_, i) => line[i] ?? "");
	});

	return format.file([titles.map(format.text), ...rows]);
}

function saveFile(parts, device, extension) {
	const now = new Date();
	const local = new Date(now - now.getTimezoneOffset() * 60000).toISOString();
	const time = local.slice(0, 19).replaceAll(":", "").replace("T", "-");
	const link = document.createElement("a");

	link.href = URL.createObjectURL(new Blob(parts));
	link.download = `${device.replace(/[^\w.-]+/g, "-")}-${time}.${extension}`;
	link.click();
	/* The browser needs the address until the download starts. */
	setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}
