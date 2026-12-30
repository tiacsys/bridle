/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

const DEFAULT_ADDRESS = "127.0.0.1:8080";
const SOCKET_PATH = "/telemetry";
const REFRESH_MS = 100;		/* 10 pictures in a second */
const RETRY_MS = 2000;
const QUIET_MS = 3000;		/* after this time without data, the page tells it */
const CLOCK_SLACK_US = 2e6;
const CLOCK_DRIFT = 1e-3;
const AXIS_WIDTH = 70;		/* the same for all plots, so that their times are in line */
const PLOT_HEIGHT = 170;
const SERIES_COLORS = 8;
const EVENTS_IN_LIST = 500;
const CSV_LINES = 1048576;	/* more than this is too much for a usual spreadsheet */
const RECORDING_LIMIT = 128e6;	/* bytes. In the memory, the data needs several times more. */
const STRIP_ROW_HEIGHT = 17;
const LABEL_MIN_WIDTH = 20;
/* With a code from here on, the device tells a reason. */
const CLOSE_BUSY = 4000;
/*
 * After a network failure, the device keeps the place for the lost connection until its time
 * limit ends. The default is 15 s.
 */
const BUSY_MS = 60000;
const WAITING = "Waiting until the device ends the lost connection.";
/* The page draws less often if a picture takes long: at most this part of the time. */
const DRAWING_PART = 0.25;

const $ = (id) => document.getElementById(id);

/*
 * What the page shows: a section of a run of a recording. `fixed` is a range in seconds, or null
 * to follow the newest data.
 */
const view = { recording: null, section: null, run: null, choices: null,
	       panels: [], fixed: null, dirty: false, eventsShown: null, colors: {}, drawAt: 0,
	       notice: "" };

/*
 * The connection. `lost` says that it ended without a reason, and `busyUntil` how long the page
 * waits for the place after that. `offset` is the time of this PC minus the time of the device,
 * in us.
 */
const link = { recording: null, limit: RECORDING_LIMIT, socket: null, wanted: false, retry: null,
	       offset: null, helloAt: 0, heard: 0, live: false, lost: false, busyUntil: null };

/* A CSS color with light-dark() is only usable in a canvas after the browser resolved it. */
function readColors() {
	const probe = document.createElement("i");

	document.body.append(probe);
	for (const name of ["ink", "ink-2", "grid", "event", "lost", "away",
			    ...Array.from({ length: SERIES_COLORS }, (_, i) => `series-${i + 1}`)]) {
		probe.style.color = `var(--${name})`;
		view.colors[name] = getComputedStyle(probe).color;
	}
	probe.remove();
}

function formatTime(seconds, digits = 3) {
	const sign = seconds < 0 ? "-" : "";
	const all = Math.abs(seconds).toFixed(digits);

	if (all < 60) {
		return `${sign}${all}`;
	}

	const minutes = Math.floor(all / 60);
	const rest = (all - minutes * 60).toFixed(digits);

	return `${sign}${minutes}:${rest.padStart(digits ? digits + 3 : 2, "0")}`;
}

function formatValue(value) {
	if (value === null || value === undefined) {
		return "–";
	}
	if (!Number.isFinite(value) || Number.isInteger(value)) {
		return String(value);
	}
	/* More digits only look exact. */
	return String(Math.abs(value) < 1e5 ? Number(value.toPrecision(5)) : Math.round(value));
}

function formatEvent({ source, kind, value }) {
	return `${source} ${kind}${value === null ? "" : `: ${formatValue(value)}`}`;
}

/* The same with all digits, to compare and to export */
function exactEvent({ source, kind, value }) {
	const text = typeof value === "number" ? shortText(value) : String(value);

	return `${source} ${kind}${value === null ? "" : `: ${text}`}`;
}

/* ---- the range of time ---- */

function deviceNow() {
	const run = view.run;

	/* While the connection is good, the time goes on, also without data. */
	if (link.live && run === link.recording.run) {
		return Math.max(performance.now() * 1e3 - link.offset, run.end) / 1e6;
	}
	return run.end / 1e6;
}

function shownRange() {
	if (view.fixed) {
		return view.fixed;
	}
	if (!view.run) {
		return [0, 1];
	}
	if (view.section.name !== null) {
		const { first, last } = view.section;

		return [first / 1e6, Math.max(last, first + 1e6) / 1e6];
	}

	const end = deviceNow();
	const start = view.run.start / 1e6;
	const width = Number($("window").value);

	if (!width) {
		return [start, Math.max(end, start + 1)];
	}
	/* At the begin of a run, the curves grow from the left. */
	return end < start + width ? [start, start + width] : [end - width, end];
}

/* ---- the plots ---- */

function drawBand(u, first, last, fill, text) {
	const { left, top, width, height } = u.bbox;
	const from = Math.max(u.valToPos(first / 1e6, "x", true), left);
	const to = Math.min(u.valToPos(last / 1e6, "x", true), left + width);

	if (to < left || from > left + width) {
		return;
	}
	u.ctx.fillStyle = fill;
	u.ctx.fillRect(from, top, Math.max(to - from, 5 * devicePixelRatio), height);
	if (to - from > u.ctx.measureText(text).width + 8) {
		u.ctx.fillStyle = view.colors["ink-2"];
		u.ctx.textAlign = "center";
		u.ctx.textBaseline = "top";
		u.ctx.fillText(text, (from + to) / 2, top + 4);
	}
}

function drawBehindCurves(u, number) {
	const run = view.run;

	u.ctx.save();
	u.ctx.font = `${12 * devicePixelRatio}px system-ui, sans-serif`;
	for (const { first, last } of run.breaks) {
		drawBand(u, first, last, view.colors.away, "not connected");
	}
	for (const { first, last, group } of run.losses) {
		if (group === number || group === null) {
			drawBand(u, first, last, view.colors.lost, group === null ? "events lost" : "lost");
		}
	}
	u.ctx.restore();
}

function eventsIn([from, to]) {
	return view.run.events.filter(({ time }) => time >= from * 1e6 && time <= to * 1e6);
}

function drawEventLines(u) {
	const { top, height } = u.bbox;

	u.ctx.save();
	u.ctx.strokeStyle = view.colors.event;
	u.ctx.lineWidth = devicePixelRatio;
	u.ctx.setLineDash([4 * devicePixelRatio, 3 * devicePixelRatio]);
	u.ctx.beginPath();
	for (const { time } of eventsIn([u.scales.x.min, u.scales.x.max])) {
		const x = Math.round(u.valToPos(time / 1e6, "x", true)) + 0.5;

		u.ctx.moveTo(x, top);
		u.ctx.lineTo(x, top + height);
	}
	u.ctx.stroke();
	u.ctx.restore();
}

/* One panel for the channels of a group that have the same unit. */
function makePanel(number, indexes) {
	const group = view.run.groups[number];
	const unit = group.channels[indexes[0]].unit;
	const box = document.createElement("div");
	const title = document.createElement("h3");
	const small = document.createElement("small");
	const axis = {
		stroke: () => view.colors["ink-2"],
		grid: { stroke: () => view.colors.grid, width: 1 },
		ticks: { stroke: () => view.colors.grid, width: 1 },
	};

	box.className = "panel";
	small.textContent = unit ? ` in ${unit}` : "";
	title.append(group.name, small);
	box.append(title);
	$("panels").append(box);

	const plot = new uPlot({
		width: box.clientWidth,
		height: PLOT_HEIGHT,
		ms: 1e-3,
		padding: [8, 12, 0, 0],
		scales: {
			x: { time: false, range: () => shownRange() },
			y: {
				range: (u, min, max) => min === null ? [0, 1] :
							uPlot.rangeNum(min, max, 0.1, true),
			},
		},
		axes: [
			{ ...axis, size: 28, values: (u, ticks) => {
				const step = ticks.length > 1 ? ticks[1] - ticks[0] : 1;
				let digits = 0;

				/* A step of 2.5 needs one digit. */
				while (digits < 6 && Math.abs(step * 10 ** digits -
							      Math.round(step * 10 ** digits)) > 1e-6) {
					digits++;
				}

				return ticks.map((tick) => formatTime(tick, digits));
			} },
			{ ...axis, size: AXIS_WIDTH },
		],
		legend: { markers: { width: 0, fill: (u, i) => view.colors[`series-${i}`] } },
		cursor: { sync: { key: "telemetry" }, drag: { x: true, y: false, setScale: false } },
		series: [
			{ label: "Time", value: (u, at, series, index) =>
				formatTime((index === null ? u.data[0].at(-1) : at) ?? 0) },
			...indexes.map((index, i) => ({
				label: group.channels[index].name,
				stroke: () => view.colors[`series-${i + 1}`],
				width: 2,
				value: (u, value, series, at) => {
					/* Without a cursor, the legend shows the newest value. */
					const shown = at === null ? u.data[series].at(-1) : value;

					return shown === undefined || shown === null ? "–" :
					       `${formatValue(shown)} ${unit}`;
				},
			})),
		],
		hooks: {
			drawAxes: [(u) => drawBehindCurves(u, number)],
			draw: [drawEventLines],
			setSelect: [(u) => {
				if (u.select.width > 0) {
					setFixed([u.posToVal(u.select.left, "x"),
						  u.posToVal(u.select.left + u.select.width, "x")]);
					u.setSelect({ left: 0, top: 0, width: 0, height: 0 }, false);
				}
			}],
		},
	}, [[], ...indexes.map(() => [])], box);

	plot.over.addEventListener("dblclick", () => setFixed(null));
	return { group, indexes, box, plot };
}

function makePanels() {
	view.panels.forEach(({ plot, box }) => {
		plot.destroy();
		box.remove();
	});
	view.panels = [];
	for (const [number, group] of view.run.groups.entries()) {
		const units = Map.groupBy(group.channels.keys(), (i) => group.channels[i].unit);

		for (const indexes of units.values()) {
			for (let i = 0; i < indexes.length; i += SERIES_COLORS) {
				view.panels.push(makePanel(number, indexes.slice(i, i + SERIES_COLORS)));
			}
		}
	}
}

/* ---- the events ---- */

/*
 * The labels of the events. Each one starts at its time. If there is no free row, it shortens the
 * label before it. The line of a label ends at the plots, and another text can interrupt it.
 */
function showStrip() {
	const range = shownRange();
	const plot = view.panels[0]?.plot;
	const strip = $("strip");

	strip.replaceChildren();
	if (!plot) {
		return;
	}

	const context = plot.ctx;
	const rows = Array.from({ length: Math.floor(strip.clientHeight / STRIP_ROW_HEIGHT) },
				() => ({ start: -Infinity, end: -Infinity, text: null }));
	const left = plot.over.getBoundingClientRect().left - strip.getBoundingClientRect().left;
	const scale = plot.over.clientWidth / (range[1] - range[0]);
	const labels = [];

	context.save();
	context.font = getComputedStyle(strip).font;
	for (const event of eventsIn(range)) {
		const x = left + (event.time / 1e6 - range[0]) * scale;
		const row = rows.find(({ end }) => end <= x) ??
			    rows.reduce((best, one) => one.start < best.start ? one : best);

		if (row.end > x) {
			/* Too many events: the lines in the plots and the list remain. */
			if (x - row.start < LABEL_MIN_WIDTH) {
				continue;
			}
			row.text.style.width = `${x - row.start - 3}px`;
		}

		const label = document.createElement("span");
		const text = document.createElement("span");
		const top = rows.indexOf(row) * STRIP_ROW_HEIGHT;

		text.textContent = formatEvent(event);
		label.append(text);
		label.style.left = `${x}px`;
		label.style.top = `${top}px`;
		label.style.height = `${strip.clientHeight - top}px`;
		labels.push(label);
		Object.assign(row, { start: x, text,
				     end: x + 12 + context.measureText(text.textContent).width });
	}
	context.restore();
	strip.append(...labels);
}

function showEvents() {
	const { states } = view.run;
	const events = eventsOf(view.section);
	const newest = events.at(-1);

	$("states").replaceChildren(...[...states.values()].flatMap(({ source, kind, value }) => {
		const name = document.createElement("dt");
		const text = document.createElement("dd");

		name.textContent = `${source} ${kind}`;
		text.textContent = formatValue(value);
		return [name, text];
	}));

	if (view.eventsShown === `${events.length} ${newest?.time}`) {
		return;
	}
	view.eventsShown = `${events.length} ${newest?.time}`;
	$("events").replaceChildren(...events.slice(-EVENTS_IN_LIST).reverse().map((event) => {
		const item = document.createElement("li");
		const time = document.createElement("time");
		const text = document.createElement("span");

		time.textContent = formatTime(event.time / 1e6);
		text.textContent = formatEvent(event);
		item.append(time, text);
		return item;
	}));
}

/* ---- the whole page ---- */

function showState(state, text) {
	$("state").dataset.state = state;
	$("state").textContent = text;
}

/* The last message for the user, and the problems of the data */
function showProblems() {
	const text = [view.notice, ...(view.run?.problems ?? [])].filter(Boolean).join("\n");

	$("problem").textContent = text;
	$("problem").hidden = !text;
}

function showProblem(text) {
	view.notice = text;
	showProblems();
}

function setFixed(range) {
	view.fixed = range;
	view.drawAt = 0;
	$("live").disabled = !range;
	view.dirty = true;
}

/* ---- the choice of a run ---- */

/* The data of each start of the device, and then the runs of the scripts in it */
function sectionsOf(recording) {
	const { runs } = recording;

	return runs.flatMap((run, i) => [wholeSection(run), ...scriptSections(run)].map((section) => {
		const number = section.number === null ? "" : `${section.number}: `;
		const text = section.name === null ? "All data" :
			     `${number}${section.name}, at ${formatTime(section.zero / 1e6)}`;
		const device = runs.length > 1 ? `, start ${i + 1} of the device` : "";
		const isRunning = link.live && run === link.recording.run && section.last === run.end;
		const status = statusOf(section, isRunning);

		return { ...section, text: `${text}${device}${status ? ` (${status})` : ""}` };
	}));
}

/* The same section with the data that came in the meantime */
function findSection(sections, wanted) {
	return sections.find(({ run, name, zero }) =>
		run === wanted.run && zero === wanted.zero && (name === null) === (wanted.name === null));
}

function showChoices() {
	const sections = sectionsOf(view.recording);
	const texts = sections.map(({ text }) => text);

	if (JSON.stringify(texts) !== view.choices) {
		view.choices = JSON.stringify(texts);
		$("run").replaceChildren(...texts.map((text, i) => new Option(text, i)));
	}
	$("run").value = sections.indexOf(findSection(sections, view.section));
}

function chooseRun(index) {
	showProblem("");
	showSection(sectionsOf(view.recording)[index]);
}

function showRecording(recording) {
	view.recording = recording;
	view.choices = null;
	$("save").disabled = false;
	$("save-csv").disabled = false;
	showSection(wholeSection(recording.run));
}

function showSection(section) {
	const { run } = section;

	view.section = section;
	view.run = run;
	view.eventsShown = null;
	setFixed(null);
	/* A run of a script always fills the plots. */
	$("window").disabled = section.name !== null;
	$("empty").hidden = true;
	$("device").textContent = run.device;
	document.title = `${run.device} – Telemetry`;
	readColors();
	makePanels();
}

function render() {
	const run = view.run;

	if (link.live) {
		const quiet = performance.now() - link.heard;

		if (quiet > QUIET_MS) {
			showState("wait", `Connected, no data for ${Math.round(quiet / 1e3)} s`);
		} else {
			showState("on", "Connected");
		}
	}
	if (!run || (!view.dirty && !(link.live && !view.fixed)) || performance.now() < view.drawAt) {
		return;
	}
	view.dirty = false;

	const started = performance.now();

	view.section = findSection(sectionsOf(view.recording), view.section);
	for (const { group, indexes, plot } of view.panels) {
		plot.setData([group.time, ...indexes.map((i) => group.values[i])]);
	}
	showStrip();
	showEvents();
	showChoices();
	$("size").textContent = `${(view.recording.size / 1e6).toFixed(1)} MB`;

	const lost = run.losses.reduce((sum, { group, count }) => {
		sum[group === null ? "events" : "samples"] += count;
		return sum;
	}, { samples: 0, events: 0 });

	$("lost").hidden = run.losses.length === 0;
	$("lost").textContent = `Lost: ${lost.samples} samples, ${lost.events} events`;
	showProblems();

	/* The plots draw after this function, but before the next one of these. */
	queueMicrotask(() => {
		const now = performance.now();

		view.drawAt = now + (now - started) * (1 / DRAWING_PART - 1);
	});
}

/* ---- the connection ---- */

function receive(bytes) {
	const now = performance.now() * 1e3;
	const message = CBOR.decode(bytes);

	link.heard = performance.now();
	if (message[0] === 0) {
		const hello = message[1];
		const offset = now - Number(hello.now);
		const slack = CLOCK_SLACK_US + (now - link.helloAt) * CLOCK_DRIFT;
		const sameClock = Math.abs(offset - link.offset) < slack;

		/* After a restart, the time of the device starts again: this is a new run. */
		link.recording ??= new Recording();

		const before = link.recording.run;

		link.recording.add(bytes, !sameClock);
		link.offset = offset;
		link.helloAt = now;
		link.live = true;
		link.lost = false;
		link.busyUntil = null;
		if (view.recording !== link.recording || link.recording.run !== before) {
			showRecording(link.recording);
		}
	} else {
		link.recording.add(bytes);
	}
	view.dirty = true;
	if (link.recording.size > link.limit) {
		disconnect();
		showProblem("The recording is full, so the page closed the connection. Save the " +
			    "recording. If you connect again, a new recording starts.");
	}
}

/* The recording is only in the memory of the browser. */
function isUnsaved() {
	return link.recording !== null && link.recording.size > link.recording.savedSize;
}

function mayDiscard() {
	return !isUnsaved() || confirm("The data of the device is not saved. Do you want to discard it?");
}

function connect() {
	const address = $("address").value.trim();
	let socket;

	if (link.recording?.size > link.limit) {
		if (!mayDiscard()) {
			return;
		}
		link.recording = null;
	}
	clearTimeout(link.retry);
	showProblem("");
	link.wanted = true;
	$("toggle").textContent = "Disconnect";
	showState("wait", link.busyUntil === null ? "Connecting …" : WAITING);
	try {
		socket = new WebSocket(`ws://${address}${SOCKET_PATH}`);
	} catch (error) {
		disconnect();
		showProblem(`"${address}" is not a valid address.`);
		return;
	}
	socket.binaryType = "arraybuffer";
	link.socket = socket;
	socket.onmessage = ({ data }) => {
		try {
			receive(new Uint8Array(data));
		} catch (error) {
			disconnect();
			showProblem(error.message);
		}
	};
	socket.onclose = ({ code, reason }) => {
		if (link.socket !== socket) {
			return;
		}
		link.socket = null;
		link.lost ||= link.live;
		link.live = false;
		view.dirty = true;
		if (code === CLOSE_BUSY && link.lost) {
			link.busyUntil ??= performance.now() + BUSY_MS;
		}
		if (code === CLOSE_BUSY && performance.now() < link.busyUntil) {
			showState("wait", WAITING);
			link.retry = setTimeout(connect, RETRY_MS);
		} else if (code >= CLOSE_BUSY) {
			disconnect();
			showState("bad", "Refused");
			showProblem(reason);
		} else {
			showState("bad", "No connection. The page tries again.");
			link.retry = setTimeout(connect, RETRY_MS);
		}
	};
}

function disconnect() {
	const socket = link.socket;

	clearTimeout(link.retry);
	link.wanted = false;
	link.live = false;
	link.lost = false;
	link.busyUntil = null;
	link.socket = null;
	socket?.close();
	$("toggle").textContent = "Connect";
	showState("off", "Not connected");
	view.dirty = true;
}

/* ---- recordings ---- */

function openRecording(bytes, name = "") {
	/* A file that is not a recording changes nothing. */
	const recording = Recording.fromFile(bytes, name);

	if (!mayDiscard()) {
		return;
	}
	disconnect();
	showProblem("");
	link.recording = null;
	$("window").value = "0";
	showRecording(recording);
	showState("off", `Recording ${name}`);
}

async function readFile({ target }, open) {
	const [file] = target.files;

	target.value = "";
	if (!file) {
		return;
	}
	showProblem("");
	try {
		open(new Uint8Array(await file.arrayBuffer()), file.name);
	} catch (error) {
		showProblem(`${file.name}: ${error.message}`);
	}
}

/* A large file can need more memory than the browser has. */
function save(extension, getParts) {
	showProblem("");
	try {
		saveFile(getParts(), view.run.device, extension);
		return true;
	} catch (error) {
		showProblem(`The page cannot save this file: ${error.message}`);
		return false;
	}
}

function saveRecording() {
	const { recording } = view;
	const { size } = recording;

	if (save("cbor", () => recording.messages)) {
		recording.savedSize = size;
	}
}

function saveCsv() {
	/* The newest data can be younger than the last picture. */
	const section = findSection(sectionsOf(view.recording), view.section);
	const lines = countLines(section);

	if (lines <= CSV_LINES ||
	    confirm(`The file gets up to ${lines} lines. This can take minutes, and a usual spreadsheet ` +
		    `can open only ${CSV_LINES}. Do you want to continue?`)) {
		save("csv", () => [makeCsv(section, $("comma").checked)]);
	}
}

$("connect").addEventListener("submit", (event) => {
	event.preventDefault();
	if (link.wanted) {
		disconnect();
	} else {
		connect();
	}
});
$("live").addEventListener("click", () => setFixed(null));
$("window").addEventListener("change", () => setFixed(null));
$("run").addEventListener("change", ({ target }) => chooseRun(Number(target.value)));
$("save").addEventListener("click", saveRecording);
$("save-csv").addEventListener("click", saveCsv);
$("comma").checked = usesDecimalComma();
$("open").addEventListener("click", () => $("file").click());
$("file").addEventListener("change", (event) => readFile(event, openRecording));
window.addEventListener("beforeunload", (event) => {
	if (isUnsaved()) {
		event.preventDefault();
	}
});
window.addEventListener("resize", () => {
	view.panels.forEach(({ box, plot }) => plot.setSize({ width: box.clientWidth, height: PLOT_HEIGHT }));
	view.dirty = true;
});
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", () => {
	readColors();
	view.dirty = true;
});

setInterval(render, REFRESH_MS);

const wantedDevice = new URLSearchParams(location.search).get("device");

$("address").value = wantedDevice ?? (location.host || DEFAULT_ADDRESS);
if (wantedDevice || location.host) {
	connect();
}
