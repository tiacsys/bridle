-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The message handler does not return.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

print("ready")
while true do
    xpcall(forever, forever)
end
