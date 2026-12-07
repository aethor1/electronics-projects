# Project status: done, have, need, to do

Last updated 2026-12-07. Nothing new has been tested on hardware since 2026-11-25.

## Done

| What | Evidence |
| --- | --- |
| Board picked and bought: Waveshare ESP32-S3-Touch-LCD-2.8 | In hand |
| Speaker playback over USB power | Heard on the board (2026-10-31) |
| Touchscreen + microSD file browser, colour fix (RGB565 byte order) | Confirmed on the board |
| Power/performance optimization (`d87c08d`) | Flashed 2026-11-20 as part of `241abed`: boots, plays from SD |
| Wi-Fi upload, QR codes, USB drive mode, buttons, earbuds build, Mac app (`241abed`) | Flashed 2026-11-20: Wi-Fi AP starts and stops. **The phone could not open the upload page** ("This site can't be reached") |
| Upload-page fix (DNS + phone connectivity checks), on-screen volume, UI redesign (`298a4e8`) | Builds and host tests pass, UI previews in `docs/ui/`. **Not flashed yet** |
| Earbud research: the stock speaker output can drive the earbuds in **mono** with no booster or capacitors | Checked against the APA2068 datasheet and the board schematic |

Branch `feature/wifi-usb-upload` is draft PR #1. `main` is still the known-good `8f03337`.

## Have

- Waveshare board, 16 GB microSD, 3000 mAh battery pack (JLJLUP LP103665)
- 2× 1500 µF capacitors (only needed for the later stereo upgrade)
- Panasonic RP-HJE120 earbuds and "earbud adapters" (still to confirm these are 3.5 mm panel jacks)
- Stock speaker (its cable gets reused for the earbud wiring)
- Multimeter, momentary buttons, wire

## Need

| Item | For | Blocking? |
| --- | --- | --- |
| Adafruit MiniBoost (ordered, not arrived) | Stereo earbuds only | No: mono works without it |
| Resistor kit with **150 kΩ** in the R7 package size (check 0402 vs 0603 first) | Charge current from 2 A down to 1.2 A | Not for first use; first charges are supervised |
| 1 kΩ ×3 (R47 + 2 bleeders) and 33 Ω ×2 (optional earbud limit) | Stereo upgrade / hearing margin | No |
| 2× 16–33 Ω resistors | Dummy loads for audio tests | Nice to have |
| Kapton tape, heat-shrink | Insulating the jack wiring and later the booster | Yes, for the earbud wiring |
| 1.25 mm 4-pin lead for J9 | Only if the stock speaker cable gets damaged | No |
| A Mac to borrow | Building the Mac app | Only for the Mac app |
| Filament and calipers | Enclosure | Only for the case |

## To do (in order)

1. **Order parts** and check the MiniBoost tracking. Shipping is the slowest step.
2. **Battery safety check:** meter the pack voltage and polarity. Red must land on J1 pin 1 (BAT+); a reversed plug can kill the charger chip.
3. **Flash `298a4e8`.** Test Wi-Fi upload with mobile data off and on. Read `http_requests=` in the serial `status` line:
   - `0` while the phone shows an error: the phone isn't talking to the player (mobile data, https, or that phone).
   - More than `0`: a bug on the player's side.
4. **Test USB drive mode:** copy a song, eject, and check that the player restarts and the COM port comes back.
5. **Battery firmware:**
   - GPIO7 keeps the board on, GPIO6 power button (long-press off).
   - GPIO8 battery %, and a safe low-battery shutoff.
   - Until this exists the board turns off as soon as the power button is released. That's expected.
6. **First charge, supervised:** stock R7 charges at 2 A (about 0.67C, unverified for this pack). Keep it out of any case and touch-check every 15 min.
7. **Earbuds (mono, bridged speaker output):**
   - Firmware: a mono earbuds build, with the gain cap worked out again in the new volume units.
   - Wiring: speaker cable wire A → jack tip + ring, wire B → sleeve. The sleeve must not touch board ground.
   - Test: AC volts at the jack first, then earbuds held away from the ears with the knob at its lowest.
8. **Buttons:** J8 pin 9 (GPIO43) and pin 10 (GPIO44) to GND. There's already 499 Ω on the board for GPIO43, so no extra resistor is needed. Then decide the mapping.
9. **Runtime test:** full charge, then play until the auto-shutoff.
10. **Enclosure:** measure, CAD in Onshape, print, fit, then check charging temperature inside the case.
11. **Mac app:** build on a borrowed Mac with `mac-app/build-app.sh`, fix compile errors, test USB and Wi-Fi sending.
12. **Wrap up:** load songs, take photos, update docs, mark PR #1 ready and merge.
13. **Optional:** stereo upgrade (MiniBoost, R47 = 1 kΩ, capacitors, bleeders, R7 = 150 kΩ) once the parts arrive.

## Risks to plan around

| If… | Then… |
| --- | --- |
| The upload page still won't load | Use the `http_requests` counter (above). Try a different phone and plain `http://` |
| The COM port disappears after USB mode | Unplug and replug. If it still won't come back, hold BOOT and tap RESET |
| The amp sounds weak or distorted on battery | It's below its recommended 4.5 V there. The MiniBoost fixes it |
| The pack gets hot while charging | Stop. Swap R7 for 150 kΩ before charging again |
| The MiniBoost never arrives | Mono is the final audio setup |
| No Mac is available | Phone/Safari upload and USB drive mode still work without the app |
