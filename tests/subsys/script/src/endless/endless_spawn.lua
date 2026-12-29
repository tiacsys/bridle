-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- New functions start all the time.
function teardown()
    print("teardown")
end

local function again()
    while true do
        pcall(spawn, again)
        pcall(sleep, 0)
    end
end

print("ready")
again()
