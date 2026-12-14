import Foundation
import PlayerCore
import XCTest

final class UpdateTests: XCTestCase {
    func testReleaseTags() {
        XCTAssertEqual(Updates.version(tag: "mp3-v1.0.0"), Version("1.0.0"))
        for tag in ["v1.0.0", "mp3-v1.0", "mp3-v1.0.0-rc1", "mp3-v", "flash-v1.0.0"] {
            XCTAssertNil(Updates.version(tag: tag))
        }
    }

    func testPublishedFirmwareMetadata() throws {
        let manifest = try FirmwareManifest(
            "version=1.0.0\nsize=1712528\nsha256=2af747f54f3d04fc0c4423287a565e548541782cf44ef9c19d12ce52df8f0be3\n")
        XCTAssertEqual(manifest.version, Updates.version(tag: "mp3-v1.0.0"))
        XCTAssertEqual(manifest.size, 1_712_528)
    }

    func testUpdateDecisions() {
        let old = Version("1.0.0"), new = Version("1.0.10")
        XCTAssertTrue(Updates.hasAppUpdate(latest: new, installed: Version("1.0.9")))
        XCTAssertFalse(Updates.hasAppUpdate(latest: old, installed: old))
        XCTAssertFalse(Updates.hasAppUpdate(latest: old, installed: new))
        XCTAssertFalse(Updates.hasAppUpdate(latest: new, installed: nil))
        XCTAssertFalse(Updates.hasAppUpdate(latest: nil, installed: old))
        XCTAssertTrue(Updates.hasPlayerUpdate(latest: old, installed: nil))
        XCTAssertFalse(Updates.hasPlayerUpdate(latest: old, installed: old))
        XCTAssertFalse(Updates.hasPlayerUpdate(latest: nil, installed: old))
    }

    func testSummaries() {
        let old = Version("1.0.0"), new = Version("1.1.0")
        XCTAssertEqual(Updates.summary(latest: nil, app: old, player: nil), "No updates have been published yet.")
        XCTAssertEqual(Updates.summary(latest: old, app: old, player: PlayerInfo("version=1.0.0")),
                       "Mac app 1.0.0 is up to date. The player is up to date.")
        XCTAssertEqual(Updates.summary(latest: new, app: old, player: PlayerInfo()),
                       "Mac app update 1.1.0 is available. Player update 1.1.0 is available.")
        XCTAssertEqual(Updates.summary(latest: old, app: nil, player: nil),
                       "Latest release is 1.0.0, but this app's version is unknown. No readable player is connected to check.")
    }

    func testFailureMessages() {
        XCTAssertTrue(Updates.checkFailure(URLError(.notConnectedToInternet)).contains("internet"))
        XCTAssertTrue(Updates.checkFailure(NSError(domain: "GitHub", code: 403)).contains("403"))
        XCTAssertTrue(Updates.checkFailure(NSError(domain: "GitHub", code: 500)).contains("500"))
        XCTAssertFalse(Updates.checkFailure(CocoaError(.coderReadCorrupt)).contains("internet"))
    }
}
