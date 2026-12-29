-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- A plain search compares millions of characters.
function teardown()
    print("teardown")
end

local text = ("a"):rep(6000)
local part = ("a"):rep(3000) .. "b"
print("ready")
while true do
    pcall(string.find, text, part, 1, true)
end
