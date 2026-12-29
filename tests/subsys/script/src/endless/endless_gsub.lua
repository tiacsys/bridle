-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Lua cannot yield in a function that C code calls.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local function replace()
    while true do
        pcall(forever)
    end
end

print("ready")
while true do
    pcall(string.gsub, "x", "x", replace)
end
