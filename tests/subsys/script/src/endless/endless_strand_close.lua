-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- A function with a variable that runs forever at its end.
function teardown()
    print("teardown")
end

local function forever()
    while true do
        pcall(error)
    end
end

local mt = {__close = forever}
print("ready")
parallel(function()
    local x <close> = setmetatable({}, mt)
    sleep(0.01)
    forever()
end, function()
    local x <close> = setmetatable({}, mt)
    sleep(1000)
end)
