-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- This function needs hours, and no hook runs in C code.
function teardown()
    print("teardown")
end

print("ready")
while true do
    pcall(table.move, {}, 1, 2000000000, 2)
end
