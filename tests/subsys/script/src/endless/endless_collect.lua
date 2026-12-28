-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each collection reads the complete heap.

function teardown()
    print("teardown")
end

local t = {}
for i = 1, 200 do
    t[i] = {}
end
local collect = collectgarbage
print("ready")
while true do
    collect()
end
