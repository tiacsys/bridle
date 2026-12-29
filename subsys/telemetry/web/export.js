/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

"use strict";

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
