-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- tonumber() skips the spaces.
function teardown()
    print("teardown")
end

local text = (" "):rep(8000)
local tonumber = tonumber
print("ready")
while true do
    tonumber(text)
end
