-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- packsize() reads the long format.

function teardown()
    print("teardown")
end

local format = ("b"):rep(8000)
local packsize = string.packsize
print("ready")
while true do
    packsize(format)
end
