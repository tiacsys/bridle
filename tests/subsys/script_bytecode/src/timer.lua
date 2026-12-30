-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- A join() after the end of the timer

function main()
    local t = timer.start(0)
    sleep(0.05)
    t:join()
end
