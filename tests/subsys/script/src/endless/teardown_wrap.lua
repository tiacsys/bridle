-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- teardown() calls a coroutine that ended during main(). Lua then closes it.

local function forever()
    while true do
    end
end

local mt = {__close = forever}
local function body()
    local x <close> = setmetatable({}, mt)
    table.sort({3, 2, 1}, forever)
end

call = coroutine.wrap(body)

function main()
    print("ready")
    call()
end

function teardown()
    print("teardown")
    pcall(call)
    forever()
end
