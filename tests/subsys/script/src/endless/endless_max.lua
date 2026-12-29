-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- max() compares each text with the next one.
function teardown()
    print("teardown")
end

local function max(...)
    while true do
        math.max(...)
    end
end

local t = {}
local text = ("9"):rep(4000)
for i = 1, 100 do
    t[i] = text
end
print("ready")
max(table.unpack(t))
