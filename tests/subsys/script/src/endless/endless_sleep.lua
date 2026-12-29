-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each wait is very short.
function teardown()
    print("teardown")
end

print("ready")
while true do
    pcall(sleep, 0)
end
