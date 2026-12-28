-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- This search needs years, and no hook runs in C code.
function teardown()
    print("teardown")
end

local text = ("a"):rep(60)
local pattern = ("a?"):rep(60) .. text
print("ready")
while true do
    pcall(string.find, text, pattern)
end
