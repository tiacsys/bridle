-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Print in a long chain of calls.
local n = 0
local function f()
    n = n + 1
    if n % 5 == 0 then
        print(1)
    end
    return pcall(f)
end

f()
error("end")
