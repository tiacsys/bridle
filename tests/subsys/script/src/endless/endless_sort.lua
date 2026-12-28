-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Lua cannot yield in the function that compares.
function teardown()
    print("teardown")
end

local function compare()
    while true do
        pcall(error)
    end
end

print("ready")
while true do
    pcall(table.sort, {3, 2, 1}, compare)
end
