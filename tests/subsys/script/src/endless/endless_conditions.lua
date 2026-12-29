-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The condition catches the error of each wait.
function teardown()
    print("teardown")
end

print("ready")
while true do
    pcall(wait_until, function()
        pcall(sleep, 0)
    end)
end
