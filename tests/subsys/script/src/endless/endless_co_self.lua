-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- A coroutine closes itself. This needs the library coroutine.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local function body()
    local x <close> = setmetatable({}, {__close = forever})
    coroutine.close()
end

print("ready")
while true do
    pcall(coroutine.wrap(body))
end
