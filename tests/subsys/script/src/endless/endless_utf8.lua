-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- utf8.len() reads the long text. This needs the library utf8.
function teardown()
    print("teardown")
end

local text = ("a"):rep(8000)
local len = utf8.len
print("ready")
while true do
    len(text)
end
