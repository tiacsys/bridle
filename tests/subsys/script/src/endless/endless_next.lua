-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- next() skips all empty fields.
function teardown()
    print("teardown")
end

local t = {}
for i = 1, 1000 do
    t[i] = i
end
for i = 1, 1000 do
    t[i] = nil
end
print("ready")
while true do
    next(t)
end
