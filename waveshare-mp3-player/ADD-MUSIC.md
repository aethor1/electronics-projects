# Add music, buttons, earbuds (feature branch)

## 2026-12-13 update: what changed

| Area | Now |
| --- | --- |
| Power | GPIO7 is driven high first thing at boot, so the board stays on after `BAT_PWR` is released. `BAT_PWR` (GPIO6): one click = play/pause; hold 1 s = menu with Sleep, Power off, Restart (sleep turns fully off after 8 hours, or at once if the battery is low); click while asleep = wake; hold to turn on from fully off. Auto-sleep: after 10 minutes with no music playing, no Wi-Fi/USB transfer, no computer connected, and no touch or button press, sleeps silently (or powers off if battery is low) |
| Battery | GPIO8 voltage gives %, time left and time to full on the Info tab. Starts from guesses (120 mA playing, 1.2 A charging) and learns the real numbers. Shuts down after 15 s under 3.30 V |
| Touch / scroll | Song list scrolls properly: touch reports that drop out for under 60 ms no longer count as letting go |
| Tabs | Swipe left for the next tab, right for the one before (Play, Songs, Apps, Add, Info). Sliders, scrolling, menus and open apps are not affected. |
| Buttons | `BAT_PWR` (GPIO6): click = play/pause (or wake from sleep), hold 1 s = power menu, hold to turn on from off. Outside buttons to GND (internal pull-ups): GPIO44 (RXD, J8 pin 10) click = volume up, double click = next song, hold = volume up repeating; GPIO43 (TXD, J8 pin 9) click = volume down, double click = previous song, hold = volume down repeating. On-board `BOOT` (GPIO0): click = volume up, double click = next song, hold = volume down repeating. Any button held during boot does nothing until released once. RESET is wired to the chip's reset pin, so it always restarts and can never be a volume button |
| Seek | Drag the bar on Now Playing. Lengths come from each song's Xing header |
| Playing | Next song starts by itself. Shuffle is saved. A song that fails to open is skipped, 3 in a row at most |
| Library | Up to 512 songs (was 128), title + artist rows. The artist is the folder name, or the part before " - " |
| Search | Songs tab, magnifier button: matches title or artist, ignores capitals, accents and apostrophes |
| Playlists | `.m3u8` files in `/Playlists` on the card show up in the Songs tab |
| Settings & Apps | `/Player/settings.txt` (from the Mac app) controls theme colours, the queue, a Delete song option (both off unless switched on there), and which games and school apps show in Apps. See [APP-CONTRACT.md](APP-CONTRACT.md) |
| School apps | Flashcards (decks from the Mac app or typed on the player), Geometry (solves and draws, exact answers like 5√3), Units, Moles and Atoms (ported from the TI-84 Evo apps). Screens: [docs/school](docs/school) |
| USB drive | Cancel closes the screen without a restart. "Added music" restarts to load new music, or says "No music was added". Ejecting on the computer still restarts by itself |
| Earbuds volume | Earbuds build starts at 58% volume the first time, then remembers her level |
| Card updates | `/Player/update.bin` + `/Player/update.txt`, SHA-256 checked, written to a spare slot; goes back to the old version if the new one does not start |
| Screens | Deeper purple default theme, Apps tab with Games and School inside, file size removed, time left on the right |

**Checked on the board (USB power, speaker build, earlier revision):** 201 songs listed, boot in 1.9 s, seek while playing and
paused, next song starting by itself, shuffle and previous, 24 spot checks of starting and seeking, new screens,
USB drive copy of 200 songs with eject and restart. **Also checked 2026-12-13:** `/Player/settings.txt`, playlists, song delete, good, damaged and crashing card updates,
and all 8 games opening and closing while music plays. **NOT yet tested on the real player:** scroll fix, power button
sleep/menu, BOOT and external buttons, USB Cancel/"Added music", earbuds 58% volume, playing the games by finger,
dragging the seek bar by finger, and everything on battery power.

The battery % cannot tell "no pack plugged in" apart from "charging": with USB only, ignore the number.

Serial commands added: `battery`, `seek <seconds>`, `shuffle`, `volume <0-100>`, `songs`, `playlists`, `queue`, `open <row>`, `menu <row>`, `menu-close`, `play-next`, `delete`, `games`, `school`, `app <index>`, `app-close`, `app-back`, `tap <x> <y>`, `sleep`, `power-off`, `restart`, `power-menu`.

**Status:** `241abed` was flashed by the owner on 2026-11-20: boots, plays from SD, `wifi-on`
starts the AP (63 KB free heap). The changes below (2026-11-20 update) are compile + host-test
+ screenshot checked only. Known-good hardware baseline: `8f03337`.

## 2026-11-20 update: what changed

- **Upload page fix (likely cause: phone kept using mobile data).** The player now runs a DNS
  server that answers every name with 192.168.4.1 and answers the OS "is there internet?"
  probes (Android `/generate_204` `/gen_204`, Apple `/hotspot-detect.html`
  `/library/test/success.html`, Windows `/connecttest.txt` `/ncsi.txt`, Firefox `/success.txt`)
  like the real servers do. No captive-portal popup. `http://mp3.player/` also works (type the
  `http://`); the QR code and screen still use the IP.
- **Diagnostics:** each request is logged on serial as `HTTP GET /path`; `status` adds
  `http_requests=` (this Wi-Fi session) `stations=` `volume=` `gain_q12=`.
- **On-screen volume:** slider on Now Playing (0-100), saved in NVS 1.5 s after the last change.
  See [Volume](#volume).
- **New UI:** handheld look (dark body, green LCD window, magenta play button, pixel-font labels),
  custom bottom nav instead of the stock tab view, larger QR codes with a 4-module white quiet
  zone. Screens: [docs/ui](docs/ui/overview.png). Rendered on a PC from the same `src/PlayerUi.cpp`
  the firmware uses: `python tools/ui_preview/run.py` (Linux; gcc, plus g++-multilib for a
  32-bit build so LVGL heap numbers match the board).

![All screens](docs/ui/overview.png)

## Needs a hardware check (this update)

1. **Upload page on the phone that failed** (Android + Chrome?): join, open `http://192.168.4.1`.
   Watch serial: no `HTTP GET /` line at all = the phone never sent it to the player (mobile
   data routing); `HTTP GET /generate_204` lines = DNS + probes work. If it still fails, turn
   off mobile data and retry. Also try `http://mp3.player/`.
2. iPhone too (Safari), and that no "Log in to network" popup appears.
3. The 5-min idle timeout still fires with a phone joined (background app traffic must not
   count; only page/API requests do).
4. Volume: slider feel, level after reboot, no distortion at 100 with the knob all the way up
   (if it distorts, lower `kSpeakerMaxGainQ12`), and VolumeUp/VolumeDown if mapped.
5. Earbuds build: starts at 58% (44/4096) the first time, then remembers her level, and never goes above 226/4096.
6. New UI on the real LCD: colors, pixel font legibility, touch targets (nav, slider), QR
   scanning distance, LVGL heap with a 128-file folder (`status` heap; preview: 60 KB of 96 KB).

## Volume

- Slider 0-100 → digital gain before the DAC on a cubic curve (50 ≈ -18 dB). Gain is Q12
  (1/4096 steps) instead of the old Q6 (1/64); the old fixed gain is exactly `g*64` in Q12.
- Only the audio task changes the gain (`SET_VOLUME` command); the UI just queues it.
- Speaker: default **54** (= old 5/64, +0.05 dB), max = **-6 dB** below full scale (6.4x the old
  fixed level). No boost above unity.
- Earbuds: 100 on the slider = the hard cap 226/4096 (compile-time checked), default **58**
  (= 44/4096). Stored separately (`vol_ear`): starts at 58% the first time, then remembers her level.
- **The analog knob still sets the ceiling after the DAC.** Turn it fully up to let the slider
  cover the whole range.

New **Add** tab (tabs are now Play / Songs / Apps / Add / Info):

## Wi-Fi upload (iPhone or Mac)

```
Add → Wi-Fi ─► player becomes Wi-Fi "Addy's MP3-Player" (pw whyisadityasupercool)
              screen: QR 1 = join Wi-Fi   ──(phone joins)──►   QR 2 = http://192.168.4.1/
              Safari page: Choose MP3s → per-song progress → "Done – turn off Wi-Fi"
```

- Music pauses while Wi-Fi is on (Wi-Fi and audio share CPU core 0).
- Wi-Fi turns itself off after **5 min with no requests** (not counted while a song is
  arriving), when the page/Mac app presses Done, or on the player's Done button.
- Uploads are raw `PUT /api/upload` bodies (name in `X-File-Name`, URL-encoded), streamed
  through a 32 KB buffer to `/Music/.upload-*.tmp`, size-checked, then renamed. Existing
  files are never overwritten: same name + same size = "already on the player",
  different size = `Name (2).mp3`. Leftover temp files are deleted next time.
- Names are made FAT-safe identically on the player (`sanitizeUploadName`) and in the
  Mac app (`PlayerName.forSong`): printable ASCII, no `\/:*?"<>|`, max 100 chars.
- Endpoints: `GET /`, `GET /api/status`, `GET /api/files`, `PUT /api/upload`,
  `POST /api/done`. Anything else is 404 (unexpected bodies are discarded, not buffered).
- DNS + connectivity-probe answers (see the update above) instead of a captive portal: the
  probes get "success", so no captive mini-browser (bad at file pickers on iOS). Android 10+
  also probes over HTTPS, which the player can't answer, so Android may still show
  "limited connectivity"; hence the on-screen "turn off mobile data" hint.

## USB drive (Mac/PC)

```
Add → USB drive ─► audio closes its file ─► card exported as "Addy MP3 Player" drive
                   computer copies into /Music ─► Eject on computer ─► player restarts
```

- The board's USB port normally is the USB-Serial/JTAG port (flashing + serial). Drive
  mode starts TinyUSB, which takes the port over, so **the COM port disappears** until
  the player restarts. Flashing and `inspect_player.py` are unchanged otherwise.
- Ejecting on the computer restarts the player by itself. Cancel (or 5 min without a
  computer) closes the screen without a restart unless files on the card changed. "Added
  music" restarts to load new music, or says "No music was added". Before a restart the
  USB PHY is handed back to USB-Serial/JTAG (that setting survives a software reset). If
  the COM port ever doesn't come back, unplug/replug or hold BOOT + tap RESET.
- Cancel or "Added music" while a computer has accessed the drive asks for a second tap
  ("eject first").
- Writes `/.addys-mp3-player` so the Mac app can recognise the card.
- Dot-files (`._Song.mp3` from macOS, temp files) are now skipped by the scanner and
  the file browser.
- Build without it: remove `-DPLAYER_USB_DRIVE=1` in `platformio.ini`.

## Physical buttons

On-board **BAT_PWR** (GPIO6) and **BOOT** (GPIO0), plus two outside buttons to GND:
**GPIO43 (TXD, J8 pin 9)** and **GPIO44 (RXD, J8 pin 10)**, internal pull-ups. GPIO43/44 are
UART0 TX/RX. The boot ROM prints on GPIO43, but the board already has 499 Ω in series, so no
extra resistor is needed.
The on-board **RESET** button is wired to the chip's reset pin, so it always restarts the
player and can never be a volume button.

Current mapping in `include/PlayerConfig.h` (not yet tested on the real player):

| | Single | Double | Hold |
| --- | --- | --- | --- |
| BAT_PWR (GPIO6) | Play/pause (wake when asleep) | — | Power menu (1 s); turn on from off |
| Outside TXD (GPIO43, J8 pin 9) | Volume down | Previous | Volume down repeating (0.7 s, then 0.2 s) |
| Outside RXD (GPIO44, J8 pin 10) | Volume up | Next | Volume up repeating (0.7 s, then 0.2 s) |
| BOOT (GPIO0) | Volume up | Next | Volume down repeating (0.7 s, then 0.2 s) |

Actions available: `PlayPause`, `Next`, `Previous`, `Restart`, `WakeScreen`, `VolumeUp`,
`VolumeDown` (±5), `None`.
A button with no double/long action reacts on release; otherwise a single click waits
out the 300 ms double-click window. Any button held during boot is ignored until released
once. Media buttons work with the screen off and don't wake it. Debounce 25 ms. Ignored
while Wi-Fi/USB mode is open.

## Earbuds build

`platformio.exe run -e earbuds`: mono, for earbuds wired across the bridged speaker output. The
bridge doubles the voltage, so the cap is 226/4096 (3 dB above the first 160 limit) (`kEarbudMaxGainQ12`,
compile-time checked), starting at 58% (44/4096) the first time and then remembering her level.
ESP8266Audio's `SetGain` is a no-op, so nothing can bypass the cap. **Start with the knob at its
lowest; the cap value needs a real listening/dummy-load check.** Never put earbuds on the speaker build.

Calculated full-scale loudness in the RP-HJE120 (16 ohm, 96 dB/mW), knob all the way up. R55 keeps the
knob from going past about +6 to +10 dB of amp gain, depending on the pot's 20% tolerance:

| Build and slider | Jack voltage | Loudness |
| --- | --- | --- |
| Earbuds, 58 (default) | 0.05-0.07 V | 87-91 dB |
| Earbuds, 100 (cap) | 0.23-0.37 V | 101-105 dB |
| Speaker build by mistake | 2.1-3.3 V | 120-124 dB, dangerous |

Not measured yet. Check the AC volts at the jack with dummy loads before anyone listens.

## Serial commands added

`wifi-on`, `wifi-off`, `usb-drive`, `rescan`, `add`, `info` (`storage` still works);
`status` reports `transfer=0/1/2 volume= gain_q12= http_requests= stations=`. While Wi-Fi is
on, every HTTP request prints `HTTP <method> <path>`.

## Build results (2026-11-20, compile only)

| Env | Flash (of 3 MB app) | Static RAM |
| --- | --- | --- |
| waveshare-speaker-test | 1,377,581 B (43.8%) | 221,952 B (67.7%) |
| earbuds | 1,377,613 B | 221,952 B |
| battery-candidate (160 MHz) | 1,377,581 B | 221,952 B |

(+70 KB flash vs 2026-11-16: Montserrat 28 + two pixel fonts, DNS server, new UI.)

Host tests: all previous tests plus upload-name rules, Wi-Fi QR escaping, JSON
escaping, 5-min timeout (incl. `millis()` wrap) and button click/double/long/bounce.

## Needs hardware checks (from 2026-11-16, still open)

1. Free heap with Wi-Fi on (`status`), QR readability on the 2.8" LCD, iPhone join + upload,
   upload speed, phone-lock interruptions, the 5-min timeout.
2. USB drive: Finder/Explorer mount, copy, eject → restart, COM port comes back.
3. Buttons: bounce, double-click feel, booting with a button held.
4. Earbud loudness at the cap, on the mono build.
5. The Mac app: [mac-app/README.md](mac-app/README.md) (written on Windows, never compiled).
