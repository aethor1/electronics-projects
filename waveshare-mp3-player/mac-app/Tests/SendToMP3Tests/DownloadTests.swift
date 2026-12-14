import Foundation
import XCTest
@testable import SendToMP3

final class DownloadTests: XCTestCase {
    func testRejectsMismatchedReleaseAssets() throws {
        let prefix = "https://github.com/aethor1/electronics-projects/releases/download/"
        for path in ["mp3-v1.0.1/firmware.bin", "mp3-v1.0.0/other.bin"] {
            let asset = MP3Release.Asset(name: "firmware.bin", browser_download_url: try XCTUnwrap(URL(string: prefix + path)))
            let release = MP3Release(tag_name: "mp3-v1.0.0", draft: false, prerelease: false, assets: [asset])
            XCTAssertThrowsError(try release.asset("firmware.bin"))
        }
    }

    func testPublishedFirmware() async throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["MP3_TEST_DOWNLOADS"] == "1")
        let config = URLSessionConfiguration.ephemeral
        if let token = ProcessInfo.processInfo.environment["MP3_TEST_GITHUB_TOKEN"] {
            config.httpAdditionalHeaders = ["Authorization": "Bearer \(token)"]
        }
        let latest = try await ReleaseService.latest(session: URLSession(configuration: config))
        let release = try XCTUnwrap(latest)
        let (image, manifest) = try await ReleaseService.firmware(release)
        try manifest.verify(image)
        XCTAssertEqual(manifest.version, release.version)
        print("Verified \(release.tag_name) firmware (\(image.count) bytes)")
    }

    func testConvertGeneratedAudio() async throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["MP3_TEST_DOWNLOADS"] == "1")
        let files = FileManager.default
        let root = files.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try files.createDirectory(at: root, withIntermediateDirectories: false)
        defer { try? files.removeItem(at: root) }
        let tools = root.appendingPathComponent("tools")
        try await ConversionTools.prepare(in: tools)
        func run(_ name: String, _ args: [String]) throws {
            let process = Process()
            process.executableURL = tools.appendingPathComponent(name)
            process.currentDirectoryURL = root
            process.arguments = args
            try process.run()
            process.waitUntilExit()
            XCTAssertEqual(process.terminationStatus, 0, name)
        }
        try run("deno", ["--version"])
        try run("ffmpeg", ["-loglevel", "error", "-f", "lavfi", "-i", "sine=frequency=440:duration=1", "input.wav"])
        let input = root.appendingPathComponent("input.wav")
        try run("yt-dlp", ["--ignore-config", "--enable-file-urls", "--no-playlist", "--playlist-items", "1",
                           "-x", "--audio-format", "mp3", "--audio-quality", "0", "--embed-metadata", "--ffmpeg-location", tools.path,
                           "-o", "output.%(ext)s", "--", input.absoluteString])
        try run("ffprobe", ["-v", "error", "-show_entries", "stream=codec_name,duration", "output.mp3"])
        let output = try Data(contentsOf: root.appendingPathComponent("output.mp3"))
        XCTAssertGreaterThan(output.count, 1000)
    }
}
