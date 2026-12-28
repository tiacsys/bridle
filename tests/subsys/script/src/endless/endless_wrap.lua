-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Coroutines start coroutines. This needs the library coroutine.
function teardown()
    print("teardown")
end

local function f()
    while true do
        coroutine.wrap(f)()
    end
end

print("ready")
while true do
    pcall(f)
end
