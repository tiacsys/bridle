-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The condition never returns.
function teardown()
    print("teardown")
end

local function forever()
    while true do
        pcall(error)
    end
end

print("ready")
while true do
    pcall(wait_until, forever)
end
