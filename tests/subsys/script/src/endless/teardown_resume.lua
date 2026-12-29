-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- teardown() continues a coroutine that was closed during the stop.

local function forever()
    while true do
    end
end

local mt = {__close = forever}
local function body()
    local x <close> = setmetatable({}, mt)
    table.sort({3, 2, 1}, forever)
end

co = coroutine.create(function()
    local x <close> = setmetatable({}, mt)
    coroutine.yield()
end)

function main()
    coroutine.resume(co)
    print("ready")
    coroutine.close(co)
end

function teardown()
    print("teardown")
    coroutine.resume(co)
    coroutine.close(co)
    coroutine.resume(co)
    forever()
end
