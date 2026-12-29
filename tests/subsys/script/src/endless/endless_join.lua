-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each function ends at once.
function teardown()
    print("teardown")
end

print("ready")
while true do
    spawn(function() end):join()
end
