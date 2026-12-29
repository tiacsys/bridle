-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each comparison reads the long texts.
function teardown()
    print("teardown")
end

local a = ("a"):rep(5000)
local b = a .. "b"
a = a .. "a"
print("ready")
while true do
    local x = a == b, a == b, a == b, a == b, a == b, a == b, a == b
end
