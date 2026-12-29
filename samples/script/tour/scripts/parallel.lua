-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

local function dispense()
    pump.move(5)
    wait_until(pump.finished)
    print("pump ready")
end

local function warm_up()
    for power = 20, 100, 40 do
        heater.set(power)
        print("power", power)
        sleep(0.1)
    end
    print("heater ready")
end

function main()
    parallel(dispense, warm_up)
    print("both ready")
end

function teardown()
    heater.set(heater.OFF)
end
