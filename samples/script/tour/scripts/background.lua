-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

local function pulse()
    while true do
        heater.set(100)
        sleep(0.1)
        heater.set(heater.OFF)
        sleep(0.1)
    end
end

function main()
    local pulses = spawn(pulse)
    pump.move(5)
    wait_until(pump.finished)
    pulses:cancel()
    print("ready", pulses:finished())
end

function teardown()
    heater.set(heater.OFF)
    print("power", heater.get())
end
