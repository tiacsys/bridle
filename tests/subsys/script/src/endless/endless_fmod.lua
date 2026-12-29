-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- fmod() converts the texts to numbers.
function teardown()
    print("teardown")
end

local text = ("9"):rep(6000)
local fmod = math.fmod
print("ready")
while true do
    fmod(text, text)
end
