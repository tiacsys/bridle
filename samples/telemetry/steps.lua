-- SPDX-FileCopyrightText: 2026 TiaC Systems
-- SPDX-License-Identifier: Apache-2.0

-- Each print() is an event in the telemetry.
for i = 1, 3 do
    print("step " .. i)
    sleep(1)
end
