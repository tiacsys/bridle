-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The variable runs code at the end of its block.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local mt = {__close = forever}
local function block()
    local x <close> = setmetatable({}, mt)
    error("x")
end

print("ready")
while true do
    pcall(block)
end
