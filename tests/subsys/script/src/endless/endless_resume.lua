-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- A hook ends only the inner coroutine. This needs the library coroutine.
function teardown()
    print("teardown")
end

local function forever()
    while true do
    end
end

local function outer()
    while true do
        coroutine.resume(coroutine.create(forever))
    end
end

print("ready")
while true do
    coroutine.resume(coroutine.create(outer))
end
