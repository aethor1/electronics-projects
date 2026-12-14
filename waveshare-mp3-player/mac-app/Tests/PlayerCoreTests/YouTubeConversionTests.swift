import Foundation
import PlayerCore
import XCTest

final class YouTubeConversionTests: XCTestCase {
    private let fm = FileManager.default
    private var root: URL!
    private var tools: URL { root.appendingPathComponent("tools folder", isDirectory: true) }
    private var downloads: URL { root.appendingPathComponent("Downloads", isDirectory: true) }

    override func setUpWithError() throws {
        root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        try fm.createDirectory(at: tools, withIntermediateDirectories: true)
        try fm.createDirectory(at: downloads, withIntermediateDirectories: true)
    }

    override func tearDownWithError() throws {
        try fm.removeItem(at: root)
    }

    private func convert(_ script: String, progress: (Double) -> Void = { _ in }) throws -> URL {
        let stub = tools.appendingPathComponent("yt-dlp")
        let setup = """
        #!/bin/sh
        tools=$(dirname "$0")
        printf '%s\\n' "$@" > "$tools/arguments"
        printf '%s' "$PATH" > "$tools/path"
        while [ $# -gt 0 ]; do
            if [ "$1" = "-P" ]; then out=$2; fi
            shift
        done
        printf '%s' "$out" > "$tools/staging"
        song="$out/Café [dQw4w9WgXcQ].mp3"

        """
        try Data((setup + script + "\n").utf8).write(to: stub)
        try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: stub.path)
        return try YouTubeVideo("https://youtu.be/dQw4w9WgXcQ")
            .convert(tools: tools, downloads: downloads, progress: progress)
    }

    private func recorded(_ name: String) throws -> String {
        try String(contentsOf: tools.appendingPathComponent(name), encoding: .utf8)
    }

    func testAcceptsOnlySingleYouTubeVideos() throws {
        let video = "https://www.youtube.com/watch?v=dQw4w9WgXcQ"
        for link in [
            video, " \(video)\n", "http://youtube.com/watch?v=dQw4w9WgXcQ", "https://m.youtube.com/watch?v=dQw4w9WgXcQ",
            "https://youtu.be/dQw4w9WgXcQ?t=43", "https://www.youtube.com/shorts/dQw4w9WgXcQ",
            "https://www.youtube.com/live/dQw4w9WgXcQ", "https://www.youtube.com/watch?v=dQw4w9WgXcQ&list=PL123&index=4"
        ] {
            XCTAssertEqual(try YouTubeVideo(link).url.absoluteString, video, link)
        }
        XCTAssertEqual(try YouTubeVideo("https://music.youtube.com/watch?v=dQw4w9WgXcQ").url.absoluteString,
                       "https://music.youtube.com/watch?v=dQw4w9WgXcQ")
        for link in [
            "", "dQw4w9WgXcQ", "--exec", "file:///etc/passwd", "https://example.com/watch?v=dQw4w9WgXcQ",
            "https://youtube.com.example.com/watch?v=dQw4w9WgXcQ", "https://notyoutube.com/watch?v=dQw4w9WgXcQ",
            "https://youtube.com@example.com/watch?v=dQw4w9WgXcQ", "https://me@youtube.com/watch?v=dQw4w9WgXcQ",
            "https://youtube.com:8080/watch?v=dQw4w9WgXcQ", "https://www.youtube.com/playlist?list=PL123",
            "https://www.youtube.com/watch?list=PL123", "https://www.youtube.com/@channel",
            "https://youtu.be/short", "https://www.youtube.com/watch?v=dQw4w9WgXcQ%0A"
        ] {
            XCTAssertThrowsError(try YouTubeVideo(link), link)
        }
    }

    func testConvertsWithExactArgumentsAndCleansUp() throws {
        var values: [Double] = []
        let file = try convert("""
        echo '[download]  42.5% of 3.00MiB'
        echo '[download] 100% of 3.00MiB'
        echo 'WARNING: harmless' >&2
        printf song > "$song"
        echo "$song"
        """) { values.append($0) }
        XCTAssertEqual(values, [0.425, 1])
        XCTAssertEqual(file.lastPathComponent, "Café [dQw4w9WgXcQ].mp3")
        XCTAssertEqual(try Data(contentsOf: file), Data("song".utf8))
        let staging = try recorded("staging")
        XCTAssertFalse(fm.fileExists(atPath: staging))
        XCTAssertEqual(try recorded("path"), "\(tools.path):/usr/bin:/bin")
        XCTAssertEqual(try recorded("arguments").split(separator: "\n").map(String.init), [
            "--ignore-config", "--js-runtimes", "deno", "--ffmpeg-location", tools.path,
            "--no-playlist", "--playlist-items", "1", "--match-filters", "!is_live",
            "-x", "--audio-format", "mp3", "--audio-quality", "0", "--embed-metadata",
            "--windows-filenames", "--encoding", "utf-8", "--progress", "--newline",
            "--print", "after_move:filepath", "-P", staging,
            "-o", "%(title).100B [%(id)s].%(ext)s", "--", "https://www.youtube.com/watch?v=dQw4w9WgXcQ"
        ])
    }

    func testKeepsExistingDownloads() throws {
        let existing = downloads.appendingPathComponent("Café [dQw4w9WgXcQ].mp3")
        try Data("original".utf8).write(to: existing)
        let script = "printf new > \"$song\"; echo \"$song\""
        XCTAssertEqual(try convert(script).lastPathComponent, "Café [dQw4w9WgXcQ] (2).mp3")
        XCTAssertEqual(try convert(script).lastPathComponent, "Café [dQw4w9WgXcQ] (3).mp3")
        XCTAssertEqual(try Data(contentsOf: existing), Data("original".utf8))
    }

    func testReportsToolErrorsAndCleansUp() throws {
        XCTAssertThrowsError(try convert("""
        printf partial > "$song"
        echo 'ERROR: Video unavailable' >&2
        echo 'extra detail' >&2
        exit 1
        """)) { error in
            XCTAssertTrue(error.localizedDescription.contains("ERROR: Video unavailable"), error.localizedDescription)
        }
        XCTAssertFalse(fm.fileExists(atPath: try recorded("staging")))
        XCTAssertEqual(try fm.contentsOfDirectory(atPath: downloads.path), [])
    }

    func testRejectsAnythingButOneRegularMP3() throws {
        for script in [
            "exit 0",
            "echo \"$song\"",
            ": > \"$song\"; echo \"$song\"",
            "ln -s /bin/sh \"$song\"; echo \"$song\"",
            "mkdir \"$song\"; echo \"$song\"",
            "printf a > \"$song\"; printf b > \"$out/other.mp3\"; echo \"$song\"",
            "printf a > \"$song\"; echo \"$out/other.mp3\""
        ] {
            XCTAssertThrowsError(try convert(script), script)
            XCTAssertFalse(fm.fileExists(atPath: try recorded("staging")), script)
            XCTAssertEqual(try fm.contentsOfDirectory(atPath: downloads.path), [], script)
        }
    }
}
