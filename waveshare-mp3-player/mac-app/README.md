# Send to MP3 Player

**Install on macOS 13 or newer.** Open the latest [MP3 player release](https://github.com/aethor1/electronics-projects/releases), download `Send-to-MP3-Player.zip`, unzip it, and drag **Send to MP3 Player** into Applications. Open it once. If macOS blocks it, go to **System Settings → Privacy & Security → Open Anyway**, then confirm. If macOS asks for access to removable volumes, allow it.

Plug the player into your Mac and choose **Add → USB drive** on the player. Use **Songs** to import MP3s, **Playlists** to put them in order, and **Player** to change settings. Click **Eject** before unplugging. When you copy a firmware update, eject and leave the player powered until it restarts.

Use **Flashcards** to create a deck or add the **Geometry starter**. Edit the front and back of each card and use the row menu to reorder or remove cards. **Paste Cards** accepts Quizlet's default tab-separated export, two-column CSV, and lines separated by ` - `. **Import** opens UTF-8 `.txt` and `.csv` files. Choose **Player deck** in the format picker when importing a player deck file with escaped line breaks. Preview the cards, add them to the editor, then click **Save** to write them to the player.

The player holds up to 60 decks, with up to 500 cards and 64 KB per deck. Renaming a deck moves its saved study progress. Deleting a deck also deletes its progress.

**Ship an update.** Set `kFirmwareVersion` in `include/PlayerConfig.h` to the new three-part version. Push the reviewed commit to `aethor1/electronics-projects` with the matching tag, such as `mp3-v1.0.1`. The tag workflow builds the matching Mac app and earbuds firmware and publishes the zip, `firmware.bin`, and `firmware.txt`. For a local Mac build, run `swift test` and `bash build-app.sh` from `mac-app/`.
