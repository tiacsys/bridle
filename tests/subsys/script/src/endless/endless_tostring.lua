-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- print() calls the metamethod.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local t = setmetatable({}, {__tostring = forever})
print("ready")
while true do
    pcall(print, t)
end
