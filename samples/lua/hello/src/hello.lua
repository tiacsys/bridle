-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

print("hello.lua is loaded")

-- main.c calls this function. The function board() is in main.c.
function greet(name)
	return "Hello " .. name .. ", this is " .. _VERSION .. " on " .. board()
end
