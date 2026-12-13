# Project status: done, have, need, to do

Last updated 2026-12-13: battery firmware, seek, shuffle, scroll fix, power sleep/menu, button mappings, USB Cancel/"Added music", settings file, and card firmware updates are written. **Earbuds are mono, final.** Themes, playlists, song delete, games and card updates passed on the real player over USB. Scrolling by finger, the buttons, sleep, and anything on battery are still untested.

**Deadline: everything done by Thu 2026-12-24.** Day-by-day plan: [GOOGLE-TASKS.md](GOOGLE-TASKS.md).

## Done

| What | Evidence |
| --- | --- |
| Board picked and bought: Waveshare ESP32-S3-Touch-LCD-2.8 | In hand |
| Speaker playback over USB power | Heard on the board (2026-10-31) |
| Touchscreen + microSD file browser, colour fix (RGB565 byte order) | Confirmed on the board |
| Power/performance optimization (`d87c08d`) | Flashed 2026-11-20 as part of `241abed`: boots, plays from SD |
| Wi-Fi upload, QR codes, USB drive mode, buttons, earbuds build, Mac app (`241abed`) | Flashed 2026-11-20: Wi-Fi AP starts and stops. **The phone could not open the upload page** ("This site can't be reached") |
| Upload-page fix, on-screen volume, UI redesign, pause during uploads (`9cbfba3`) | Flashed 2026-12-10. The upload page loads on the phone. An actual MP3 upload is still untested |
| Battery latch, power button, battery % and time left, seek, shuffle, auto-next, 512-song library, Apps tab, deeper purple (2026-12-13) | Host tests pass. See [ADD-MUSIC.md](ADD-MUSIC.md#2026-12-13-update-what-changed) for what was checked on the board |
| Scroll fix (<60 ms touch dropout hold), power sleep/menu, BOOT + external button mappings, USB Cancel/"Added music", earbuds 58% volume (remembered), earbuds listening (2026-12-13) | **NOT yet tested on the real player** |
| `/Player/settings.txt`, playlists, song delete, card updates (good, damaged and crashing), USB drive on and off 6 times in a row, all 8 games open and close with music playing (2026-12-13) | Works on the player, USB power |
| School apps: Flashcards, Geometry, Units, Moles, Atoms. A 3-card round saved its progress to the card; 65 opens with music playing (2026-12-13) | Works on the player with simulated taps, USB power. Making decks in the Mac app is tested on GitHub only |
| Moles with one problem screen (Given, unit, of, Find) and the work drawn with crossed-out units. 52 app opens while a song kept exact time at 160 MHz (2026-12-13) | Works on the player with simulated taps, USB power |
| Power on `BAT_PWR`, two outside volume/skip buttons, sleep after 10 idle minutes, "Sleeping" screen, earbuds build at 160 MHz (2026-12-13) | Running on battery, with the buttons working (Aditya, 2026-12-13). The 10-minute sleep and a full battery run are still to be tested |
| Swipe left/right between tabs, earbud limit raised 3 dB to 226/4096 (2026-12-13) | Works on the player. Loudness not measured |
| Mac app: compiles, unit tests pass, pages render on GitHub's Macs (2026-12-13) | **Never run with the player** |
| Mono earbuds build, cap halved for the bridged output (2026-12-13) | Builds and host tests pass. **Never listened to** |
| Earbud research: the stock speaker output can drive the earbuds in **mono** with no booster or capacitors | Checked against the APA2068 datasheet and the board schematic |

Branch `feature/wifi-usb-upload` is draft PR #1. `main` is still the known-good `8f03337`.

## Have

- Waveshare board, 16 GB microSD, 3000 mAh battery pack (JLJLUP LP103665)
- 2× 1500 µF capacitors (unused: they were for stereo)
- Panasonic RP-HJE120 earbuds
- Two 3.5 mm panel jacks, one of them a spare
- Stock speaker (its cable gets reused for the earbud wiring)
- Multimeter, momentary buttons, wire
- Electrical tape and heat-shrink for insulation
- **No resistors at all**

## Need

| Item | For | Blocking? |
| --- | --- | --- |
| 150 kΩ SMD for R7, in R7's package size (check 0402 vs 0603 first) | Charge current from 2 A (stock 82 kΩ) down to ~1.2 A (cell max 3 A, 1.25 mm plug typically rated 1 A) | Yes, before connecting the pack and USB-C together |
| 2× 16–33 Ω through-hole, 1/4 W | Dummy loads for the audio check before the first listen | Nice to have; AC volts at the jack works without them |
| A Mac to borrow | Building the Mac app | Only for the Mac app |
| Filament and calipers | Enclosure | Only for the case |

## Earbud wiring: mono (final, decided 2026-12-12)

```
Speaker wire A -> jack tip + ring
Speaker wire B -> jack sleeve (isolated from board GND)
```

- Same sound in both ears. Needs only the stock speaker cable, one jack, and heat-shrink/tape.
- The amp board stays stock: R8 stays in place, R47 stays empty, no MiniBoost, capacitors or bleeders.
- Both wires carry amp output. If the sleeve touches GND, it shorts the amp output.
- Earbuds only. Don't plug in an aux cable to a grounded device (PC, powered speaker).
- On battery the amp gets less than its recommended 4.5 V, so it is quieter and may distort when loud.

**Volume by PWM:** you could filter a PWM pin into the amp's DC volume pin instead of the knob. That's a hardware mod (disconnect the pot wiper, add an RC filter, give up a GPIO), and the firmware's digital volume slider already does the same job, so it isn't worth it.

## To do (in order)

1. **Order parts.** Shipping is the slowest step.
2. **Battery safety check:** meter the pack voltage and polarity. Red must land on J1 pin 1 (BAT+); a reversed plug can kill the charger chip.
3. **Test a real Wi-Fi upload** with mobile data off and on. Read `http_requests=` in the serial `status` line:
   - `0` while the phone shows an error: the phone isn't talking to the player (mobile data, https, or that phone).
   - More than `0`: a bug on the player's side.
4. **Test USB drive mode:** check Cancel (closes without a restart), "Added music" (restarts if music was added, or says "No music was added"), and eject on the computer (restarts by itself and brings the COM port back).
5. **Test the latest firmware and battery operation** (NOT yet tested on the real player):
   - Scroll the song list (touch dropouts under 60 ms should not break scrolling).
   - Test `/Player/settings.txt` (theme colours, queue, Delete song, games in Apps) and card firmware updates (`/Player/update.bin` + `update.txt`).
   - On battery only (after checking polarity): hold `BAT_PWR` to turn on, let go, and the player should stay on.
   - Power button (`BAT_PWR`): one click = play/pause; hold 1 s = menu with Sleep, Power off, Restart (sleep turns fully off after 8 hours, or at once if the battery is low); click while asleep = wake; hold to turn on from fully off. Paused and untouched for 10 minutes = sleeps by itself (not while a computer is connected). Compare the battery % with a multimeter.
6. **Swap R7 before charging:** the cell's spec sheet (LP103665, 3000 mAh, 4.2 V full, 3.0 V empty) allows charging at 1C = 3 A, so the stock 2 A is fine for the cell. The weak points are the 1.25 mm plug ([JST GH is rated 1.0 A](https://www.mouser.com/datasheet/2/564/eGH-3476810.pdf); this plug's exact make is unknown), the seller's note of about 1.5 A operating current, and the board's 1.9 A coil. Change R7 from 82 kΩ to 150 kΩ (about 1.2 A) **before connecting the pack and USB-C together**. Check plug polarity with a meter first (red on J1 pin 1).
7. **Earbuds (mono, bridged speaker output).**
   - Firmware: flash the `earbuds` build first (starts at 58% volume the first time, then remembers her level). The speaker build is about 9x (19 dB) louder at full volume and is not safe in ears.
   - Wiring: speaker cable wire A → jack tip + ring, wire B → sleeve. The sleeve must not touch board ground.
   - Test: AC volts at the jack first, then earbuds held away from the ears with the knob at its lowest.
8. **Buttons (not yet tested on the real player):**
   - On-board `BAT_PWR` (GPIO6) is the power button: click = play/pause (or wake from sleep), hold 1 s = power menu, hold to turn on from fully off.
   - Outside button 1, GPIO44 (RXD, J8 pin 10) to GND: click = volume up, double click = next song, hold = keeps going up.
   - Outside button 2, GPIO43 (TXD, J8 pin 9) to GND: click = volume down, double click = previous song, hold = keeps going down. There is already 499 Ω on the board for GPIO43, so no extra resistor is needed.
   - On-board `BOOT` (GPIO0): click = volume up, double click = next song, hold = keeps going down. Inside the case, so not reachable.
   - RESET is wired to the chip's reset pin, so it always restarts the player and can never be a volume button.
9. **Runtime test:** full charge, then play until the auto-shutoff.
10. **Enclosure:** outside access to `BAT_PWR` and the two outside buttons only (BOOT, RESET and the volume knob stay inside, so set the knob first), plus the screen and the jack. A USB-C opening is needed to charge and to add music by cable. Measure, CAD in Onshape, print, fit, then check charging temperature inside the case.
11. **Mac app:** build on a borrowed Mac with `mac-app/build-app.sh`, fix compile errors, test USB and Wi-Fi sending.
12. **Wrap up:** load songs, take photos, update docs, mark PR #1 ready for review (don't merge).

## Risks to plan around

| If… | Then… |
| --- | --- |
| The upload page still won't load | Use the `http_requests` counter (above). Try a different phone and plain `http://` |
| The COM port disappears after USB mode | Unplug and replug. If it still won't come back, hold BOOT and tap RESET |
| The amp sounds weak or distorted on battery | It's below its recommended 4.5 V there. Keep the volume lower |
| The pack and USB-C are connected before R7 is changed | The cell allows it, but the thin plug may heat up at 2 A. Unplug USB-C and swap R7 to 150 kΩ (~1.2 A) first |
| No Mac is available | Phone/Safari upload and USB drive mode still work without the app |
