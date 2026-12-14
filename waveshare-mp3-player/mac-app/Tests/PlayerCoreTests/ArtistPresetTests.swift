import Foundation
import PlayerCore
import XCTest

final class ArtistPresetTests: XCTestCase {
    private func cardWithSongs(_ paths: [String], limits: String = "") throws -> PlayerCard {
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at: root, withIntermediateDirectories: false)
        addTeardownBlock { try FileManager.default.removeItem(at: root) }
        try Data().write(to: root.appendingPathComponent(PlayerCard.marker))
        try fm.createDirectory(at: root.appendingPathComponent("Player"), withIntermediateDirectories: false)
        try Data(limits.utf8).write(to: root.appendingPathComponent("Player/info.txt"))
        for path in paths {
            let song = root.appendingPathComponent("Music/" + path)
            try fm.createDirectory(at: song.deletingLastPathComponent(), withIntermediateDirectories: true)
            try Data().write(to: song)
        }
        return try PlayerCard(root: root)
    }

    func testArtistPresetsUseOnlyMatchingFoldersAndSaveOrdinaryPlaylists() throws {
        let card = try cardWithSongs(["Beyoncé/Track 10.mp3", "Beyoncé/Track 2.MP3", "Beyoncé/._Skip.mp3",
                                      "Beyoncé Live/Halo.mp3", "Unknown Artist/Beyoncé.mp3"])
        let presets = try card.snapshot().artistPresets
        XCTAssertEqual(presets.map(\.artist), ["Beyoncé", "Beyoncé Live"])
        let paths = ["/Music/Beyoncé/Track 2.MP3", "/Music/Beyoncé/Track 10.mp3"]
        XCTAssertEqual(presets.first?.songs, paths)
        XCTAssertTrue(try card.snapshot().playlists.isEmpty)

        let id = try card.createArtistPlaylist("BEYONCE\u{301}")
        XCTAssertEqual(id, "Beyoncé.m3u8")
        let state = try card.snapshot()
        XCTAssertEqual(state.artistPresets.map(\.artist), ["Beyoncé Live"])
        let list = try XCTUnwrap(state.playlists.first)
        XCTAssertEqual(list.songs, paths)
        try card.savePlaylist(list, paths: [paths[0]])
        XCTAssertThrowsError(try card.createArtistPlaylist("beyoncé"))
        XCTAssertEqual(try card.snapshot().playlists.first?.songs, [paths[0]])
    }

    func testExistingNamesAndCardLimitsCannotLeavePartialPresets() throws {
        let card = try cardWithSongs(["A/1.mp3", "A/2.mp3", "B/1.mp3", "C/1.mp3"],
                                     limits: "max_songs=1\nmax_playlists=1\n")
        XCTAssertThrowsError(try card.createArtistPlaylist("A"))
        XCTAssertThrowsError(try card.createArtistPlaylist("Missing"))
        XCTAssertTrue(try card.snapshot().playlists.isEmpty)
        _ = try card.createPlaylist("b")
        XCTAssertFalse(try card.snapshot().artistPresets.contains { $0.artist == "B" })
        XCTAssertThrowsError(try card.createArtistPlaylist("B"))
        XCTAssertThrowsError(try card.createArtistPlaylist("C"))
        let files = try FileManager.default.contentsOfDirectory(atPath: card.root.appendingPathComponent("Playlists").path)
        XCTAssertEqual(files, ["b.m3u8"])
    }
}
