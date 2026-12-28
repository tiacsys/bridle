-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

function setup()
    heater.set(20)
end

function main()
    print("power", heater.get())
    error("the test failed")
end

function teardown()
    heater.set(heater.OFF)
    print("power", heater.get())
end
