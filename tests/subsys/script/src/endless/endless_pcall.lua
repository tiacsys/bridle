-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- pcall() catches each error.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

print("ready")
while true do
    pcall(forever)
end
