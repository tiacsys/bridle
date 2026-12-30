-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

local function dispense(ml, seconds)
    local t = timer.start(seconds)
    pump.move(ml)
    wait_until(pump.finished)
    return t:join()
end

function main()
    dispense(5, 1)
    print("1 s is over")

    -- The pump needs longer than this time.
    local late = dispense(5, 0.1)
    print("late", late > 0.3)
end

function teardown()
    pump.stop()
end
