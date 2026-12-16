import CryptoKit
import Foundation
import PlayerCore
import XCTest

final class PlayerCoreTests: XCTestCase {
    private let fm = FileManager.default

    private func fakeCard() throws -> PlayerCard {
        let root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at: root, withIntermediateDirectories: false)
        addTeardownBlock { try FileManager.default.removeItem(at: root) }
        try Data().write(to: root.appendingPathComponent(PlayerCard.marker))
        let player = root.appendingPathComponent("Player")
        try fm.createDirectory(at: player, withIntermediateDirectories: false)
        try Data("version=1.0.0\napps=chess:Chess,dots:Dots & Boxes\nmax_songs=300\nmax_playlists=2\nupdate=none\n".utf8)
            .write(to: player.appendingPathComponent("info.txt"))
        return try PlayerCard(root: root)
    }

    func testLargeAccentedLibraryAndPlaylistRepairs() throws {
        let card = try fakeCard()
        let music = card.root.appendingPathComponent("Music/Édith Piaf")
        try fm.createDirectory(at: music, withIntermediateDirectories: true)
        for index in 0..<210 {
            try Data([0xFF, 0xFB]).write(to: music.appendingPathComponent("Chanson \(index).mp3"))
        }
        try Data().write(to: music.appendingPathComponent("._Ignore.mp3"))
        let source = card.root.appendingPathComponent("Beyoncé - Single.mp3")
        try Data([0xFF, 0xFB, 0x90]).write(to: source)
        let imported = try card.importSongs([source, source])
        XCTAssertEqual(try card.snapshot().songs.count, 212)
        XCTAssertEqual(imported.map(\.title), ["Single", "Single (2)"])
        XCTAssertEqual(imported.first?.artist, "Beyoncé")

        let name = try card.createPlaylist("Été: demain.")
        let original = try XCTUnwrap(card.snapshot().playlists.first)
        XCTAssertEqual(name, "Été- demain.m3u8")
        let second = try card.createPlaylist("Encore")
        XCTAssertThrowsError(try card.createPlaylist("Too many"))
        let encore = try XCTUnwrap(card.snapshot().playlists.first { $0.id == second })
        let paths = [imported[1].path, imported[0].path, imported[0].path]
        try card.savePlaylist(original, paths: paths)
        try card.savePlaylist(encore, paths: Array(paths.reversed()))
        XCTAssertEqual(try card.snapshot().playlists.first { $0.id == name }?.songs, paths)
        try card.savePlaylist(original, paths: paths.map(\.decomposedStringWithCanonicalMapping))
        let stored = try Data(contentsOf: card.root.appendingPathComponent("Playlists").appendingPathComponent(name))
        XCTAssertEqual(stored, Data((paths.joined(separator: "\n") + "\n").precomposedStringWithCanonicalMapping.utf8))
        let title = String(repeating: "Éléphant🎵", count: 30)
        try card.renameSong(imported[0], to: title)
        let afterRename = try card.snapshot()
        let renamed = try XCTUnwrap(afterRename.songs.first { $0.artist == "Beyoncé" && $0.title.hasPrefix("Éléphant") })
        XCTAssertLessThanOrEqual(renamed.filename.utf16.count, 100)
        XCTAssertLessThanOrEqual(renamed.path.utf8.count, 240)
        XCTAssertEqual(afterRename.playlists.first { $0.id == name }?.songs, [imported[1].path, renamed.path, renamed.path])
        XCTAssertEqual(afterRename.playlists.first { $0.id == second }?.songs, [renamed.path, renamed.path, imported[1].path])
        try card.deleteSong(renamed)
        let afterDelete = try card.snapshot()
        XCTAssertFalse(afterDelete.songs.contains(renamed))
        XCTAssertEqual(afterDelete.playlists.map(\.songs), [[imported[1].path], [imported[1].path]])
        let latest = try XCTUnwrap(afterDelete.playlists.first { $0.id == name })
        XCTAssertThrowsError(try card.renamePlaylist(latest, to: "encore"))
        XCTAssertEqual(try card.renamePlaylist(latest, to: "Vacances"), "Vacances.m3u8")
        try card.deletePlaylist(encore)
        XCTAssertEqual(try card.snapshot().playlists.map(\.name), ["Vacances"])
    }

    func testSongsAddedOverWiFi() throws {
        let card = try fakeCard()
        let music = card.root.appendingPathComponent("Music")
        try fm.createDirectory(at: music.appendingPathComponent("Laufey"), withIntermediateDirectories: true)
        try Data([0xFF]).write(to: music.appendingPathComponent("Laufey/Valentine.mp3"))
        try Data([0xFF]).write(to: music.appendingPathComponent("Phone Song.mp3"))
        try Data([0xFF]).write(to: music.appendingPathComponent("notes.txt"))
        let state = try card.snapshot()
        let loose = try XCTUnwrap(state.songs.first { $0.artist.isEmpty })
        XCTAssertEqual(state.songs.count, 2)
        XCTAssertEqual(loose.path, "/Music/Phone Song.mp3")
        XCTAssertEqual(state.artistPresets.map(\.artist), ["Laufey"])

        let name = try card.createPlaylist("Mix")
        let list = try XCTUnwrap(card.snapshot().playlists.first { $0.id == name })
        try card.savePlaylist(list, paths: state.songs.map(\.path))
        try card.renameSong(loose, to: "Renamed")
        let renamed = try XCTUnwrap(card.snapshot().songs.first { $0.artist.isEmpty })
        XCTAssertEqual(renamed.path, "/Music/Renamed.mp3")
        XCTAssertEqual(Set(try card.snapshot().playlists[0].songs), ["/Music/Renamed.mp3", "/Music/Laufey/Valentine.mp3"])
        try card.deleteSong(renamed)
        XCTAssertEqual(try card.snapshot().songs.map(\.path), ["/Music/Laufey/Valentine.mp3"])
        XCTAssertEqual(try card.snapshot().playlists[0].songs, ["/Music/Laufey/Valentine.mp3"])
    }

    func testSettingsAndContrast() throws {
        let card = try fakeCard()
        let initial = try card.snapshot()
        XCTAssertEqual(initial.info.games.map(\.name), ["Chess", "Dots & Boxes"])
        XCTAssertNil(initial.settings.apps)
        XCTAssertNil(initial.settings.theme)
        XCTAssertFalse(initial.settings.queue)
        XCTAssertFalse(initial.settings.delete)
        var settings = Settings("queue=1\ndelete=1\napps=\ncolor.accent=FFFFFF\n")
        XCTAssertNil(settings.theme)
        XCTAssertEqual(settings.apps, [])
        XCTAssertFalse(settings.text().contains("color."))
        for accent in Theme.presets.map(\.accent) + [0, 0xFFFFFF, 0xFF0000, 0xFFFF00] {
            let theme = Theme(accent: accent)
            XCTAssertGreaterThanOrEqual(Theme.contrast(theme["ink"], theme["accent"]), 4.5)
            XCTAssertGreaterThanOrEqual(Theme.contrast(theme["ink"], theme["accentDown"]), 4.5)
            XCTAssertGreaterThanOrEqual(Theme.contrast(theme["hi"], theme["panelHi"]), 4.5)
            XCTAssertGreaterThanOrEqual(Theme.contrast(theme["cardDim"], theme["card"]), 4.5)
            XCTAssertGreaterThanOrEqual(Theme.contrast(theme["cardInk"], theme["card"]), 4.5)
            XCTAssertGreaterThanOrEqual(Theme.contrast(theme["ink"], theme["panelHi"]), 4.5)
        }
        settings.theme = Theme(accent: 0x248BF2)
        try card.saveSettings(settings)
        XCTAssertEqual(settings.text().split(separator: "\n").filter { $0.hasPrefix("color.") }.count, 14)
        XCTAssertEqual(try card.snapshot().settings.text(), settings.text())
        settings.theme = nil
        try card.saveSettings(settings)
        XCTAssertNil(try card.snapshot().settings.theme)
        XCTAssertFalse(try String(contentsOf: card.root.appendingPathComponent("Player/settings.txt"), encoding: .utf8).contains("color."))
    }

    func testFirmwareAndDisconnect() throws {
        let card = try fakeCard()
        let payload = Data(repeating: 0xE9, count: 65_536)
        let hash = SHA256.hash(data: payload).map { String(format: "%02x", $0) }.joined()
        let manifestText = "version=1.2.0\nsize=\(payload.count)\nsha256=\(hash)\n"
        let manifest = try FirmwareManifest(manifestText)
        XCTAssertThrowsError(try card.stageFirmware(Data(), manifest: manifest))
        let player = card.root.appendingPathComponent("Player")
        XCTAssertFalse(fm.fileExists(atPath: player.appendingPathComponent("update.txt").path))
        try card.stageFirmware(payload, manifest: manifest)
        XCTAssertEqual(try Data(contentsOf: player.appendingPathComponent("update.bin")), payload)
        XCTAssertEqual(try String(contentsOf: player.appendingPathComponent("update.txt"), encoding: .utf8), manifestText)
        XCTAssertThrowsError(try card.stageFirmware(payload, manifest: manifest))
        try fm.removeItem(at: card.root.appendingPathComponent(PlayerCard.marker))
        XCTAssertThrowsError(try card.saveSettings(Settings()))
        XCTAssertEqual(try fm.contentsOfDirectory(atPath: player.path).sorted(), ["info.txt", "update.bin", "update.txt"])
    }

    func testVersionAndContractPaths() {
        XCTAssertTrue(Version("1.10.0")! > Version("1.9.99")!)
        XCTAssertNil(Version("1.1"))
        XCTAssertNil(Version("1.2.-1"))
        XCTAssertNil(PlayerInfo().version)
        XCTAssertEqual(Playlist.paths(in: "\u{FEFF}#EXTM3U\r\n/Music/Édith/Chanson.mp3\n/Music/a/._hidden.mp3\n../../etc"), ["/Music/Édith/Chanson.mp3"])
        XCTAssertEqual(FATName.part("CON", fallback: "Song", suffix: ".mp3"), "_CON.mp3")
        XCTAssertEqual(FATName.part("...", fallback: "Song", suffix: ".mp3"), "Song.mp3")
        XCTAssertEqual(FATName.part(" A/B ? ", fallback: "Song"), "A-B -")
    }

    func testID3v22Through24AndFilenameFallback() throws {
        let card = try fakeCard()
        let file = card.root.appendingPathComponent("Fallback Artist - Fallback Song.mp3")
        for version in 2...4 {
            let artist = version == 2 ? "TP1" : "TPE1"
            let title = version == 2 ? "TT2" : "TIT2"
            let artistBytes: [UInt8]
            switch version {
            case 2: artistBytes = [0, 66, 233, 97]
            case 3: artistBytes = [1, 255, 254, 66, 0, 233, 0, 97, 0]
            default: artistBytes = [3] + Array("Béa".utf8)
            }
            let titleBytes: [UInt8] = [1, 255, 254, 201, 0, 116, 0, 233, 0, 0, 0]
            let frames = frame(artist, payload: artistBytes, version: version) + frame(title, payload: titleBytes, version: version)
            let header: [UInt8] = [73, 68, 51, UInt8(version), 0, 0, 0, 0, 0, UInt8(frames.count)]
            try Data(header + frames).write(to: file)
            let tags = try SongMetadata(file: file)
            XCTAssertEqual(tags.artist, "Béa")
            XCTAssertEqual(tags.title, "Été")
        }
        try Data([73, 68, 51, 4, 0, 0, 0, 0, 1, 0, 0]).write(to: file)
        let tags = try SongMetadata(file: file)
        XCTAssertEqual(tags.artist, "Fallback Artist")
        XCTAssertEqual(tags.title, "Fallback Song")
    }

    private func frame(_ key: String, payload: [UInt8], version: Int) -> [UInt8] {
        let length = UInt8(payload.count)
        let header: [UInt8] = version == 2 ? [0, 0, length] : [0, 0, 0, length, 0, 0]
        return Array(key.utf8) + header + payload
    }
}
