-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- teardown() closes the coroutine that ran main().

local function forever()
    while true do
    end
end

local mt = {__close = forever}
local function body()
    local x <close> = setmetatable({}, mt)
    table.sort({3, 2, 1}, forever)
end

function main()
    co = coroutine.running()
    print("ready")
    body()
end

function teardown()
    print("teardown")
    coroutine.close(co)
end
