-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- The functions cancel each other and start new ones.
function teardown()
    print("teardown")
end

local handles = {}

local function cancel_all()
    while true do
        pcall(sleep, 0)
        for _, handle in pairs(handles) do
            pcall(handle.cancel, handle)
        end
    end
end

print("ready")
while true do
    for i = 1, 7 do
        pcall(function()
            handles[i] = spawn(cancel_all)
        end)
    end
    pcall(sleep, 0)
end
