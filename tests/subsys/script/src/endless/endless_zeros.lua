-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The comparison starts again after each zero.
function teardown()
    print("teardown")
end

local text = ("\0"):rep(6000)
print("ready")
while true do
    local x = text < text, text < text, text < text, text < text, text < text
end
