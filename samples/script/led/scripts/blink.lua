-- Blink the LED five times. Times are in seconds.

function main()
    led.blink(5, 0.4)
    wait_until(led.finished, {timeout = 5})
    print("blinked 5 times")
end

-- Also after an error or a stop: leave the LED off.
function teardown()
    led.off()
end
