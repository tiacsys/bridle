-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The loop converts the text to a number.
function teardown()
    print("teardown")
end

local limit = ("9"):rep(6000)
print("ready")
while true do
    for i = 1, limit do
        break
    end
end
