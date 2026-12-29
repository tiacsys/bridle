-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- All functions fill the heap.
function teardown()
    print("teardown")
end

local function fill()
    local t = {}
    while true do
        t = {t}
    end
end

print("ready")
while true do
    pcall(parallel, fill, fill, fill)
end
