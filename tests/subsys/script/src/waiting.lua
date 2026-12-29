-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Three functions: one waits, one calculates, and one did not start yet

function main()
    parallel(function()
        -- This function waits.
        sleep(0.01)
        sleep(9)
    end, function()
        sleep(0.02)
        spawn(event.now)
        while true do end
    end)
end
