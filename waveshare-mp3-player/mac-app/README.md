# MP3 Player

**Install on macOS 13 or newer.** Unzip `MP3-Player.zip` and drag **MP3 Player** into Applications. The [1.0.0 release](https://github.com/aethor1/electronics-projects/releases/tag/mp3-v1.0.0) still has the old app. Until the next release, download the Mac workflow’s build artifact.

**Connect.** Plug the player into your Mac with a USB-C data cable. Wake the screen and tap **Add → USB drive**. Leave that screen open and allow removable-volume access if prompted. The app opens your library automatically. The guide uses screenshots rendered from the same firmware UI as the player.

**Playlists.** Choose **Add** under an artist to save a playlist of their current songs, or click **New Playlist** to start from scratch. Presets use the artist folders in Music. They never replace a same-named playlist. Once saved, the list is yours to edit. New imports won’t change it. Click **+** to add a song, drag to reorder, and click **All Playlists** to go back.

**Covers.** Open a playlist and click **Choose Cover**. Change it or reset it anytime. The app keeps a small copy on this Mac and leaves the original photo alone. Seven [artist photos](Sources/SendToMP3/Resources/Artists/Credits.txt) are bundled. The marQ portrait loads from Apple Music when online. Covers are visible in the Mac app only.

**Songs and settings.** Use **Songs** to import MP3s, **Player** to change settings, and **Updates** to check for new versions. Click **Eject** before unplugging. After copying a firmware update, eject and leave the player powered until it restarts.

Use **Flashcards** to create a deck or add the **Geometry starter**. Edit the front and back of each card and use the row menu to reorder or remove cards. **Paste Cards** accepts Quizlet's default tab-separated export, two-column CSV, and lines separated by ` - `. **Import** opens UTF-8 `.txt` and `.csv` files. Choose **Player deck** in the format picker when importing a player deck file with escaped line breaks. Preview the cards, add them to the editor, then click **Save** to write them to the player.

The player holds up to 60 decks, with up to 500 cards and 64 KB per deck. Renaming a deck moves its saved study progress. Deleting a deck also deletes its progress.

**Ship an update.** Set `kFirmwareVersion` in `include/PlayerConfig.h` to the new three-part version. Push the reviewed commit to `aethor1/electronics-projects` with the matching tag, such as `mp3-v1.0.1`. The tag workflow builds the matching Mac app and earbuds firmware and publishes the zip, `firmware.bin`, and `firmware.txt`. For a local Mac build, run `swift test` and `bash build-app.sh` from `mac-app/`.
