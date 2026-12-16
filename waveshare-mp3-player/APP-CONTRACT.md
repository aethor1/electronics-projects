# How the Mac app and the player talk

The app talks to the player by writing plain files to the card while the player is in **USB drive** mode.
The player reads them when the drive is ejected. Both sides must follow this page.

All files are UTF-8 text with `\n` line ends. Unknown keys and files are ignored by both sides.
The player's card is the volume that has `/.addys-mp3-player` in its root.

| Path | Written by | What |
| --- | --- | --- |
| `/.addys-mp3-player` | player | Marks the card |
| `/Player/info.txt` | player | What this player is and can do |
| `/Player/settings.txt` | app | Theme, switches, app order |
| `/Player/update.bin`, `/Player/update.txt` | app | New firmware |
| `/Music/<Artist>/<Title>.mp3` | app | Songs. The folder is shown as the artist |
| `/Music/<Title>.mp3` | player | Songs added over Wi-Fi. The app lists them under Other songs |
| `/Playlists/<Name>.m3u8` | app and player | Playlists |
| `/Player/cards/<Deck>.txt` | app and player | Flashcard decks |
| `/Player/cards/progress/<Deck>.txt` | player | Which cards are known |

## info.txt

```
version=1.0.0
apps=chess:Chess,dots:Dots & Boxes,cards:Flashcards
school=cards
max_songs=512
max_playlists=50
update=ok
```

- `version`: firmware version, `major.minor.patch`.
- `apps`: every game and school app built into this firmware, as `id:Name`. The app must show what is listed here, not its own list.
- `school`: optional list of IDs from `apps` that appear under School instead of Games. When missing on older firmware, only known 1.0.x school IDs (`cards,geometry,units,moles,atoms`) count as School.
- `update`: result of the last firmware update: `none`, `ok`, or `failed:<reason>`.

The file is missing on firmware older than 1.0.0. Treat that as "update needed".

## settings.txt

```
queue=1
delete=0
apps=chess,flappy
color.accent=7C2DF2
```

- `queue`, `delete`: `1` shows that feature on the player, `0` hides it. Both default to `0`.
- `apps`: installed games and school apps, in the order they appear. Missing key = all of them. Empty = none. "Installing" only shows or hides an app: all of them are inside the firmware.
- `color.<name>`: six hex digits. Names: `body panel panelHi line ink muted hi card cardMid cardDim cardInk accent accentDown danger`. Missing = the default purple in `include/Theme.h`. Write all of them for a theme, or none for the default.

## Playlists

- One `.m3u8` per playlist. The file name is the playlist name.
- One absolute card path per line, in playing order: `/Music/Laufey/Valentine.mp3`. Lines starting with `#` are ignored.
- When the app deletes or renames a song it must also fix the playlists.
- The player may remove lines for songs deleted on the player.
- An artist preset creates a normal playlist from one artist folder when selected. Custom covers stay on the Mac. Neither adds new files or fields to the card.

## Flashcards

- One deck per file. The file name is the deck name. At most 60 decks, 500 cards and 64 KB per deck.
- One card per line: front, a tab, back. Inside a card, `\n` is a line break and `\\` is a backslash. Lines without a tab are skipped.
- Progress is one 8-digit hex FNV-1a hash per known card, made from the card's own text, so editing one card only resets that card.
- When the app renames or deletes a deck it does the same to the progress file.
- The player comes with no decks. The app offers a starter geometry deck.
- The player can create an empty deck and add cards to the end of a deck. It never edits or removes existing cards. A card may have an empty back.
- A name that already exists, ignoring case, is refused on both sides.

## Firmware update

1. Write `/Player/update.bin` (the raw app image from the release, at most 3 MB).
2. Then write `/Player/update.txt`:

```
version=1.0.1
size=1404141
sha256=<64 lowercase hex digits>
```

3. Eject. The player checks size and SHA-256, flashes the spare slot, deletes both files, restarts, and reports in `info.txt`.
   If the new firmware does not start properly, the old one comes back by itself.

## Releases

A GitHub release tagged `mp3-v<version>` holds `firmware.bin`, `firmware.txt` (same format as `update.txt`) and
`MP3-Player.zip` (the Mac app, for its updater). `MP3-Player.dmg` is the same app for people to download. Keep `Send-to-MP3-Player.zip` with the legacy bundle folder name for the 1.0.0 updater.
App and firmware share one version number.

## File rules

Card names are FAT32: no `\ / : * ? " < > |`, no trailing dots or spaces, at most 100 characters per part and 240 per path.
Skip macOS `._*` files. Never format the card or touch folders not listed here.
