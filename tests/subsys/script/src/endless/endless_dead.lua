-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The coroutine is dead. Its message needs memory.
function teardown()
    print("teardown")
end

local co = coroutine.create(error)
coroutine.resume(co)
print("ready")
while true do
    pcall(coroutine.resume, co)
    collectgarbage("step")
end
