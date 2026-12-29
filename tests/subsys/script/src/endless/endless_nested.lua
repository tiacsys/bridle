-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each level catches the error. A collection takes long, because of the weak keys.
function teardown()
    print("teardown")
end

local weak = setmetatable({}, {__mode = "k"})
local key = {}
for i = 1, 150 do
    local next = {}
    weak[next] = key
    key = next
end

local function nested()
    if not pcall(nested) then
        while true do
        end
    end
end

print("ready")
while true do
    pcall(nested)
end
