-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Lua converts each number to a text.
function teardown()
    print("teardown")
end

local t = {}
for i = 1, 300 do
    t[i] = 1 / i
end
print("ready")
while true do
    pcall(table.concat, t)
end
