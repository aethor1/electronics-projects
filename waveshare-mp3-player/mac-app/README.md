# MP3 Player

**Install on macOS 13 or newer.** Open `MP3-Player.dmg` and drag **MP3 Player** onto Applications. If macOS blocks the first launch, go to **System Settings > Privacy & Security** and click **Open Anyway**. The [1.0.0 release](https://github.com/aethor1/electronics-projects/releases/tag/mp3-v1.0.0) still has the old app. Until the next release, download the Mac workflow’s build artifact.

**Connect.** Plug the player into your Mac with a USB-C data cable. Wake the screen and tap **Add → USB drive**. Leave that screen open and allow removable-volume access if prompted. The app opens your library automatically. The guide uses screenshots rendered from the same firmware UI as the player.

**Playlists.** Choose **Add** under an artist to save a playlist of their current songs, or click **New Playlist** to start from scratch. Presets use the artist folders in Music. They never replace a same-named playlist. Once saved, the list is yours to edit. New imports won’t change it. Click **+** to add a song, drag to reorder, and click **All Playlists** to go back.

**Covers.** Open a playlist and click **Choose Cover**. Change it or reset it anytime. The app keeps a small copy on this Mac and leaves the original photo alone. Seven [artist photos](Sources/SendToMP3/Resources/Artists/Credits.txt) are bundled. The marQ portrait loads from Apple Music when online. Covers are visible in the Mac app only.

**Songs.** Import existing MP3s from **Songs**. For a video you have permission to download, open **YouTube to MP3** and paste a single video link. The Mac saves the MP3 to Downloads. This works with the player unplugged: click **Make an MP3 without the player** on the connection screen. Sending it to the connected player is a separate step. On first use the app downloads about 116–133 MB of tools from [yt-dlp](https://github.com/yt-dlp/yt-dlp), [Deno](https://github.com/denoland/deno) and [FFmpeg Static](https://github.com/eugeneware/ffmpeg-static). It checks their SHA-256 hashes before use and keeps them in your Mac’s Application Support folder.

**Appearance and apps.** Choose **Auto**, **Light** or **Dark** in the sidebar or View menu. Auto follows macOS. The player’s own theme and the separate **Games** and **School** lists are under **Player**.

**Updates.** Opening **Updates** checks GitHub for the latest stable MP3 release the first time. Click **Check for Updates** to check again. The Mac app and the player have separate install buttons. Save flashcard edits before updating or ejecting. After copying a firmware update, eject and leave the player powered until it restarts. Always click **Eject** before unplugging.

Use **Flashcards** to create a deck or add the **Geometry starter**. Edit the front and back of each card and use the row menu to reorder or remove cards. **Paste Cards** accepts Quizlet's default tab-separated export, two-column CSV, and lines separated by ` - `. **Import** opens UTF-8 `.txt` and `.csv` files. Choose **Player deck** in the format picker when importing a player deck file with escaped line breaks. Preview the cards, add them to the editor, then click **Save** to write them to the player.

Decks and cards can also be typed on the player, in **Apps > School > Flashcards**. They show up here the next time it connects. The player holds up to 60 decks, with up to 500 cards and 64 KB per deck. Renaming a deck moves its saved study progress. Deleting a deck also deletes its progress.

**Ship an update.** Set `kFirmwareVersion` in `include/PlayerConfig.h` to the new three-part version. Push the reviewed commit to `aethor1/electronics-projects` with the matching tag, such as `mp3-v1.0.1`. The tag workflow builds the matching Mac app and earbuds firmware and publishes the DMG, both updater zips, `firmware.bin`, and `firmware.txt`. The release page text comes from [RELEASE-NOTES.md](../RELEASE-NOTES.md). To rehearse without publishing, push to a `release-check/` branch. For a local Mac build, run `swift test` and `bash build-app.sh` from `mac-app/`. Run `MP3_TEST_DOWNLOADS=1 swift test` to also verify the latest published firmware and convert a generated test tone using the downloaded tools.
