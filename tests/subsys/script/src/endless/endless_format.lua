-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each number needs many calculations.
function teardown()
    print("teardown")
end

local format = ("%.99f"):rep(90)
local numbers = {}
for i = 1, 90 do
    numbers[i] = 1e38
end
print("ready")
while true do
    pcall(string.format, format, table.unpack(numbers))
end
