-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The message handler has an error itself.
function teardown()
    print("teardown")
end

local function f()
    error("x")
end

print("ready")
while true do
    xpcall(f, f)
end
