-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Print in a chain of library functions.
local function f()
    print(1.5)
    local s = ("x"):gsub("x", f)
end

pcall(f)
