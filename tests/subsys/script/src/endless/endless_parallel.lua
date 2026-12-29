-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- All functions run without a wait, also in parallel() inside of parallel().
function teardown()
    print("teardown")
end

local function forever()
    while true do
        pcall(error)
    end
end

local function nested()
    while true do
        pcall(parallel, forever, nested)
    end
end

print("ready")
nested()
