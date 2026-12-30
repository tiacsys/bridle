-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each print() is an event in the telemetry.
local data = {}

for i = 1, 3 do
    print("step " .. i)
    -- The memory of the script rises with each step.
    data[i] = string.rep("x", 2000)
    sleep(1)
end

-- And it falls again.
data = nil
collectgarbage()
sleep(1)
