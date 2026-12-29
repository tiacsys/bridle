-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The functions continue each other with their coroutines.
function teardown()
    print("teardown")
end

local all = {}
local function run()
    local co = coroutine.running()
    all[#all + 1] = co
    while true do
        for _, other in ipairs(all) do
            pcall(coroutine.resume, other)
        end
        pcall(sleep, 0)
        if coroutine.isyieldable() then
            pcall(coroutine.yield)
        end
    end
end

print("ready")
while true do
    all = {}
    pcall(parallel, run, run, run)
end
