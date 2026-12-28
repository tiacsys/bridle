-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each table with weak keys can need one more pass of the collector.
function teardown()
    print("teardown")
end

local t, key = {}, {}
local mt = {__mode = "k"}
for i = 1, 100 do
    local nextkey = {}
    t[i] = setmetatable({[key] = nextkey}, mt)
    key = nextkey
end
print("ready")
while true do
    collectgarbage()
end
