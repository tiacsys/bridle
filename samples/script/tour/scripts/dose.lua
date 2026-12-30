-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

params = {
    volume = { 5, unit = "ml", min = 1, max = 20, whole = true, help = "Liquid of one dose" },
    doses = { 1, min = 1, max = 5, whole = true },
    label = "test",
}

function main()
    for dose = 1, params.doses do
        pump.move(params.volume)
        wait_until(pump.finished)
        print(params.label, dose, params.volume .. " ml")
    end
end

function teardown()
    pump.stop()
end
