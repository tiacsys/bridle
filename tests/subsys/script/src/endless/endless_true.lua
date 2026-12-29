-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Conditions that are always true, in all functions
function teardown()
    print("teardown")
end

local function forever()
    while true do
        pcall(wait_until, function()
            return true
        end)
    end
end

print("ready")
while true do
    pcall(parallel, forever, forever, forever)
end
