## Which file do I need?

| I want to… | Download |
| --- | --- |
| **Install the Mac app** | **`MP3-Player.dmg`** |
| **Get the player's firmware** | **`firmware.bin`**: this is the actual firmware, version {version} |
| Nothing here | `firmware.txt`, `MP3-Player.zip` and `Send-to-MP3-Player.zip` are for the app's own updater. Leave them alone. |

## What's new in 1.1.0

- **Player:** search songs by title or artist, make flashcards on the player, centered play button.
- **Mac app:** new look with light and dark modes, YouTube to MP3, artist playlists, playlist covers, and songs added over Wi-Fi now show up.

## Install the Mac app (macOS 13 or newer)

1. Open `MP3-Player.dmg` and drag **MP3 Player** onto **Applications**.
2. Open it from Applications. The first time, macOS blocks it because it isn't from the App Store.
3. Go to **System Settings > Privacy & Security**, scroll down and click **Open Anyway**.

## Update the player

You don't need to download the firmware yourself. In the Mac app, open **Updates**, click **Copy Update to Player**, then **Eject**. Keep the player plugged in until it restarts.

<details><summary>Copy the firmware by hand</summary>

In USB drive mode, copy `firmware.bin` to `/Player/update.bin` and `firmware.txt` to `/Player/update.txt`, then eject. The player checks the file before installing it. `firmware.bin` is the app image only, so don't flash it at address 0.

SHA-256: `{sha256}`

</details>
