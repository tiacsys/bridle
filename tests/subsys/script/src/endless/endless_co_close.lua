-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- close() closes the variables. This needs the library coroutine.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local mt = {__close = forever}
local function body()
    local x <close> = setmetatable({}, mt)
    table.sort({3, 2, 1}, forever)
end

local function index()
    while true do
        local co = coroutine.create(body)
        coroutine.resume(co)
        coroutine.close(co)
    end
end

local t = setmetatable({}, {__index = index})
print("ready")
return t.x
