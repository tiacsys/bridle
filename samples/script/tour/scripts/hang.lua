-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

function main()
    heater.set(20)
    print("power", heater.get())
    while true do
        pcall(error)
    end
end

function teardown()
    heater.set(heater.OFF)
    print("power", heater.get())
end
