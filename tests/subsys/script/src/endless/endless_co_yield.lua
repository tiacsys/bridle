-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- A suspended coroutine closes its variables. This needs the library coroutine.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local function body()
    local x <close> = setmetatable({}, {__close = forever})
    coroutine.yield()
end

print("ready")
while true do
    local co = coroutine.create(body)
    coroutine.resume(co)
    pcall(coroutine.close, co)
end
