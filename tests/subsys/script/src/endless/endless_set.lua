-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The search reads the long set for each character.
function teardown()
    print("teardown")
end

local set = "[" .. ("a"):rep(4000) .. "b]*c"
local text = ("b"):rep(4000)
print("ready")
while true do
    pcall(string.find, text, set)
end
