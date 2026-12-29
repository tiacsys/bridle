-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

local function pulse()
    while true do
        heater.set(100)
        sleep(0.5)
        heater.set(heater.OFF)
        sleep(0.5)
    end
end

local function dispense()
    while true do
        pump.move(50)
        wait_until(pump.finished)
    end
end

function main()
    parallel(pulse, dispense)
end

function teardown()
    pump.stop()
    heater.set(heater.OFF)
end
