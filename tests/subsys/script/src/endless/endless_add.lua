-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each addition reads the long text.
function teardown()
    print("teardown")
end

local text = (" "):rep(6000) .. "1"
print("ready")
while true do
    local x = text + 1, text + 1, text + 1, text + 1, text + 1, text + 1
end
