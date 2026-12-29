-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- An error in a coroutine closes its variables. This needs the library coroutine.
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

print("ready")
while true do
    pcall(coroutine.wrap(body))
end
