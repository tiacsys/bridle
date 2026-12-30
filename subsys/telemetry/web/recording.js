/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

/*
 * All messages since the page connected, or those of a file. After a restart of the device, its
 * time starts again. Thus a recording has a Run for each start of the device.
 */
class Recording {
	constructor(name = "") {
		this.name = name;
		this.runs = [];
		this.size = 0;		/* bytes */
		this.savedSize = 0;
	}

	/* The run that gets the next messages */
	get run() {
		return this.runs.at(-1);
	}

	get messages() {
		return this.runs.flatMap((run) => run.messages);
	}

	/* `restarted`: the caller knows that the device started again. */
	add(bytes, restarted = false) {
		const message = CBOR.decode(bytes);
		const isHello = message?.[0] === 0;

		if (!this.run || (isHello && (restarted || !this.run.continuedBy(message[1])))) {
			const run = new Run();

			run.add(bytes);
			this.runs.push(run);
		} else {
			this.run.add(bytes);
		}
		this.size += bytes.length;
	}

	/* If a part of the file is damaged, use the messages before it. */
	static fromFile(bytes, name) {
		const recording = new Recording(name);

		for (let pos = 0; pos < bytes.length;) {
			try {
				const end = itemEnd(bytes, pos);

				recording.add(bytes.subarray(pos, end));
				pos = end;
			} catch (error) {
				const isHello = error instanceof HelloError;

				if (!recording.run) {
					throw isHello ? error :
					      new Error("The file does not start with a hello message.");
				}
				recording.run.problems.add(
					`${isHello ? error.message : "The recording is damaged or not complete."}` +
					` The page shows the data before byte ${pos}.`);
				break;
			}
		}
		if (!recording.run) {
			throw new Error("The file is empty.");
		}
		return recording;
	}
}
