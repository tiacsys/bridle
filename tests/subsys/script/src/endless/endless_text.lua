-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each long text can start a collection, because the heap is full.
function teardown()
    print("teardown")
end

local t = {}
pcall(function()
    while true do
        t[#t + 1] = ("x"):rep(300)
    end
end)
t[#t] = nil
t[#t] = nil
print("ready")
while true do
    pcall(string.rep, "x", 300)
    pcall(string.rep, "x", 100000)
end
