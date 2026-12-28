-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Lua cannot yield in a metamethod.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local function index()
    while true do
        xpcall(forever, forever)
    end
end

local t = setmetatable({}, {__index = index})
print("ready")
return t.x
