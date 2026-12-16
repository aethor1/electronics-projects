import Foundation
import ImageIO
import PlayerCore
import XCTest

final class PlaylistCoverTests: XCTestCase {
    func testLocalCoversSurviveRenameAndBadReplacement() throws {
        let fm = FileManager.default
        let storage = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try fm.createDirectory(at: storage, withIntermediateDirectories: false)
        defer { try? fm.removeItem(at: storage) }
        let covers = PlaylistCovers(volume: storage, storage: storage)
        let source = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .appendingPathComponent("../../Sources/SendToMP3/Resources/Connect/play.png").standardizedFileURL
        let original = try Data(contentsOf: source)
        try covers.save(source, for: "Chill.m3u8")
        let saved = try Data(contentsOf: covers.file("chill.m3u8"))
        XCTAssertNotNil(CGImageSourceCreateWithData(saved as CFData, nil))
        let invalid = storage.appendingPathComponent("bad.png")
        try Data("not an image".utf8).write(to: invalid)
        XCTAssertThrowsError(try covers.save(invalid, for: "Chill.m3u8"))
        try covers.rename("Chill.m3u8", to: "Sunday.m3u8")
        XCTAssertFalse(fm.fileExists(atPath: covers.file("Chill.m3u8").path))
        XCTAssertEqual(try Data(contentsOf: covers.file("Sunday.m3u8")), saved)
        try covers.remove("Sunday.m3u8")
        XCTAssertFalse(fm.fileExists(atPath: covers.file("Sunday.m3u8").path))
        XCTAssertEqual(try Data(contentsOf: source), original)
    }
}
