# Google Tasks list: finish by Christmas

Paste the block below into the AI that creates the Google Tasks. It runs from Tue 12/8 to Thu 12/24, with about 40 minutes per weekday. Soldering, printing and long tests are on weekends or overnight.

- Each week header's date is that week's Friday. Its Sat/Sun are the weekend right after that Friday.
- The four "Get …" tasks span several weeks, so any subtask that isn't in the first week has its date written in the text.

```
Independant studies week of 12/11
* Meter the battery pack voltage and check polarity: red must land on J1 pin 1, a reversed plug kills the charger (Tue)
* Ask someone to lend you their Mac on Mon 12/21 (Tue)
* Flash 298a4e8 and check the new UI and the volume slider (Wed)
* Have Claude write the battery firmware: GPIO7 latch, GPIO6 power button, GPIO8 battery %, low-battery cutoff (Wed)
* Wi-Fi upload test with mobile data off, then on; read http_requests= in the serial status line (0 = phone never reached the player, above 0 = firmware bug) (Thu)
* USB drive mode test: copy a song, eject, check the player restarts and the COM port comes back (Fri)
* Weekly check-in (Fri)
* Flash the battery firmware, then boot on battery only and test the speaker (Sat)
* Supervised first charge at the stock 2 A: out of any case, touch-check the pack every 15 min (Sat)
* Bug-fix day for anything that failed in upload, USB mode or battery, then re-test it (Sun)
* Map the jack lugs (tip, ring, sleeve) with the multimeter and find which J9 pins the speaker uses (Sun)

Independant studies week of 12/18
* Calibrate battery % against the multimeter reading (Mon)
* Full charge, then start the runtime test overnight: play until the auto-shutoff (Mon)
* Write down the runtime result (Tue)
* Stereo decision: MiniBoost AND resistors both in hand means stereo on Sat/Sun, otherwise mono is final (Tue)
* Have Claude make the earbuds firmware build for the chosen path, with the volume cap redone in Q12 units (Tue)
* Measure the board, jack, buttons and battery with calipers (Wed)
* Enclosure CAD in Onshape, part 1: board tray and battery bay (Thu)
* Enclosure CAD in Onshape, part 2: jack, button and USB-C holes, then start print v1 overnight (Fri)
* Weekly check-in (Fri)
* Solder the buttons: J8 pin 9 (GPIO43) and pin 10 (GPIO44), each to GND (Sat)
* Mono only: speaker cable wire A to jack tip + ring, wire B to sleeve, insulate with heat-shrink and tape, check the sleeve has no continuity to GND (Sat)
* Stereo only: remove R8, MiniBoost IN to the VCC side and OUT to the 5V_PCM side, R47 = 1k, 1500 uF caps in series (+ toward the amp), 1k bleeders to GND, sleeve to J8 pin 1 or 5 (Sat)
* Stereo only: bench check, amp rail 4.5-5.5 V, SE pin at least 4 V, jack DC about 0 V (Sun)
* Flash the earbuds build, dummy-load or AC-volts check at the jack, then first listen with the knob at its lowest (Sun)
* Decide the button mapping and set it in the firmware (Sun)
* Test-fit print v1, fix the CAD, start print v2 overnight (Sun)

Independant studies week of 12/25
* Build the Mac app on the borrowed Mac with mac-app/build-app.sh and send songs over USB and Wi-Fi end to end (Mon)
* Final assembly into case v2 (Tue)
* Charging-temperature check inside the case: touch-check every 15 min, stop if it gets hot (Tue)
* Load the songs (Wed)
* Final re-test: playback, earbuds, buttons, Wi-Fi upload, USB mode, battery % (Wed)
* Take photos (Wed)
* Final docs, mark PR #1 ready for review, don't merge (Thu)
* Weekly check-in (Thu)
* Gift prep and buffer, nothing new (Thu)

Get 2x 16-33 ohm dummy-load resistors
* Order 2x 16-33 ohm through-hole resistors, 1/4 W is plenty (Tue)
* Check delivery (Fri)
* Use as dummy loads for the audio check before the first earbud listen, 12/20 (Sun)

Get Adafruit MiniBoost
* Check the MiniBoost tracking (Tue)
* If it won't arrive by Mon 12/14, re-order from a faster seller (Fri)
* Check delivery, it decides stereo vs mono, 12/14 (Mon)
* Use in the stereo upgrade if it arrived, 12/19 (Sat)

Get 3x 1k ohm resistors
* Check R47's SMD size, 0402 vs 0603 (Tue)
* Order 1x 1k SMD in R47's size plus 2x 1k through-hole for the bleeders (Tue)
* Check delivery (Fri)
* Use for R47 and the two bleeders in the stereo upgrade, stereo only, 12/19 (Sat)

Get 150k ohm R7 charge resistor
* Check R7's SMD size, 0402 vs 0603 (Tue)
* Order 150k ohm SMD in R7's size, same order as the 1k if the sizes match (Tue)
* Check delivery (Fri)
* Swap R7 to 150k (charging drops from 2 A to 1.2 A) if it arrived, before the in-case charge test, 12/19 (Sat)
```

## Problems you might hit

| Problem | What to do |
| --- | --- |
| The upload page still fails | Check `http_requests=`. If it's 0, try another phone, turn mobile data off, and type `http://192.168.4.1/`. If it's above 0, it's a firmware bug, so use the Sun 12/13 bug-fix slot |
| The COM port is gone after USB mode | Unplug and replug. If it still doesn't come back, hold BOOT and tap RESET, then reflash |
| The amp is weak or distorted on battery | The amp is getting less than its recommended 4.5 V on battery. The MiniBoost fixes it. With mono, keep the volume lower |
| The pack gets hot while charging | Stop and unplug. Swap R7 to 150k before charging again |
| The MiniBoost is late | Mono is final. Nothing else in the plan depends on it |
| No Mac | Phone upload and USB drive mode still work. The Mac app is a bonus |
| A print doesn't fit | Re-measure with calipers, add 0.3-0.5 mm clearance, reprint. Thu 12/24 is buffer |
| An SMD pad lifts | Stop heating it. Run a thin wire from the resistor to the nearest via or trace, then glue it down |
