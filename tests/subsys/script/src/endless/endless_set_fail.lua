-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The search reads the long set for each character and finds nothing.
function teardown()
    print("teardown")
end

local set = "[" .. ("a"):rep(4000) .. "b]"
local text = ("c"):rep(4000)
print("ready")
while true do
    pcall(string.gsub, text, set, "")
end
