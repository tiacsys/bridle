-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

function main()
    pump.move(5)
    print("the pump moves 5 ml")
    wait_until(pump.finished)
    print("ready")

    pump.move(100)
    print("the pump moves 100 ml")
    wait_until(pump.finished, {timeout = 1})
    print("this line does not run")
end

function teardown()
    pump.stop()
end
