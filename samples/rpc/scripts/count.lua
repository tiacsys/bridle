-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

params = { count = { 3, min = 1, max = 100, help = "Lines to print" } }

function main()
    for i = 1, params.count do
        print("line", i)
        sleep(1)
    end
end

function teardown()
    print("teardown")
end
