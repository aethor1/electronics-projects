import Foundation
import PlayerCore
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

    private func run(_ tools: URL, _ name: String, _ args: [String], in folder: URL? = nil) throws -> (Int32, String) {
        let process = Process()
        let output = Pipe()
        process.executableURL = tools.appendingPathComponent(name)
        process.arguments = args
        process.currentDirectoryURL = folder
        process.environment = ProcessInfo.processInfo.environment.merging(["PATH": "\(tools.path):/usr/bin:/bin"]) { _, new in new }
        process.standardOutput = output
        process.standardError = output
        try process.run()
        let text = String(decoding: output.fileHandleForReading.readDataToEndOfFile(), as: UTF8.self)
        process.waitUntilExit()
        return (process.terminationStatus, text)
    }

    private func sendToCard(_ first: URL, _ saved: [URL], at cardRoot: URL) throws -> String {
        let files = FileManager.default
        try files.createDirectory(at: cardRoot.appendingPathComponent("Player"), withIntermediateDirectories: true)
        try Data().write(to: cardRoot.appendingPathComponent(PlayerCard.marker))
        try Data("version=1.0.0\napps=cards:Flashcards\nmax_songs=512\nmax_playlists=50\nupdate=none\n".utf8)
            .write(to: cardRoot.appendingPathComponent("Player/info.txt"))
        let card = try PlayerCard(root: cardRoot)
        let existing = try XCTUnwrap(card.importSongs([first]).first)
        let existingFile = cardRoot.appendingPathComponent(String(existing.path.dropFirst()))
        let original = try Data(contentsOf: existingFile)
        let added = try card.importSongs(saved)
        XCTAssertEqual(try Data(contentsOf: existingFile), original)
        XCTAssertEqual(Set(added.map(\.path) + [existing.path]).count, saved.count + 1)
        XCTAssertEqual(try card.snapshot().songs.count, saved.count + 1)
        for song in added {
            let copy = cardRoot.appendingPathComponent(String(song.path.dropFirst()))
            XCTAssertEqual(try Data(contentsOf: copy), try Data(contentsOf: saved[added.firstIndex(of: song)!]))
        }
        return ([existing] + added).map(\.path).joined(separator: ", ")
    }

    func testConvertGeneratedAudio() async throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["MP3_TEST_DOWNLOADS"] == "1")
        let files = FileManager.default
        let root = files.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try files.createDirectory(at: root, withIntermediateDirectories: false)
        defer { try? files.removeItem(at: root) }
        let tools = root.appendingPathComponent("tools")
        try await ConversionTools.prepare(in: tools)
        let input = root.appendingPathComponent("input.wav")
        for (name, args) in [
            ("deno", ["--version"]),
            ("ffmpeg", ["-loglevel", "error", "-f", "lavfi", "-i", "sine=frequency=440:duration=1", "-metadata", "artist=Tester", "input.wav"]),
            ("yt-dlp", ["--ignore-config", "--enable-file-urls", "--no-playlist", "--playlist-items", "1",
                        "-x", "--audio-format", "mp3", "--audio-quality", "0", "--embed-metadata", "--ffmpeg-location", tools.path,
                        "-o", "output.%(ext)s", "--", input.absoluteString]),
            ("ffprobe", ["-v", "error", "-show_entries", "stream=codec_name,duration", "output.mp3"])
        ] {
            let (status, text) = try run(tools, name, args, in: root)
            XCTAssertEqual(status, 0, "\(name): \(text)")
        }
        let output = root.appendingPathComponent("output.mp3")
        XCTAssertGreaterThan(try Data(contentsOf: output).count, 1000)
        let copies = try (2...3).map { number in
            let copy = root.appendingPathComponent("output \(number).mp3")
            try files.copyItem(at: output, to: copy)
            return copy
        }
        XCTAssertEqual(try sendToCard(output, copies, at: root.appendingPathComponent("Card")),
                       "/Music/Tester/input.mp3, /Music/Tester/input (2).mp3, /Music/Tester/input (3).mp3")
    }

    func testRealYouTube() async throws {
        try XCTSkipUnless(ProcessInfo.processInfo.environment["MP3_TEST_YOUTUBE"] == "1")
        let files = FileManager.default
        let temp = files.temporaryDirectory
        let root = temp.appendingPathComponent(UUID().uuidString)
        let tools = root.appendingPathComponent("tools")
        let downloads = root.appendingPathComponent("Downloads")
        let cardRoot = root.appendingPathComponent("Card")
        try files.createDirectory(at: downloads, withIntermediateDirectories: true)
        defer { try? files.removeItem(at: root) }
        var report = ["| Check | Result |", "| --- | --- |"]
        defer {
            let text = report.joined(separator: "\n") + "\n"
            print(text)
            if let summary = ProcessInfo.processInfo.environment["GITHUB_STEP_SUMMARY"],
               let handle = FileHandle(forWritingAtPath: summary) {
                handle.seekToEndOfFile()
                handle.write(Data(("## Real YouTube conversion\n" + text).utf8))
                handle.closeFile()
            }
        }
        func block(_ step: String, _ text: String) {
            let line = text.replacingOccurrences(of: "\n", with: " ").prefix(300)
            report.append("| \(step) | BLOCKED: \(line) |")
            print("::warning::YouTube blocked this runner at \(step), so it is unverified: \(line)")
        }
        func leftovers() throws -> Set<String> {
            Set(try files.contentsOfDirectory(atPath: temp.path).filter { $0.hasPrefix("_MEI") || UUID(uuidString: $0) != nil })
        }

        try await ConversionTools.prepare(in: tools)
        let id = "YE7VzlLtp-4"
        let (status, page) = try run(tools, "yt-dlp", [
            "--ignore-config", "--skip-download", "--print", "META|%(channel)s|%(duration)s|%(title)s|%(license)s",
            "--print", "%(description)s", "--", "https://www.youtube.com/watch?v=\(id)"
        ])
        if status != 0 {
            if YouTubeVideo.explain(page).hasPrefix("YouTube is refusing") {
                block("Video page", page)
                throw XCTSkip("BLOCKED by YouTube")
            }
            return XCTFail("Reading the video page failed: \(page)")
        }
        let meta = try XCTUnwrap(page.split(separator: "\n").first { $0.hasPrefix("META|") }).split(separator: "|").map(String.init)
        let duration = try XCTUnwrap(Double(meta[2]))
        let licence = page.split(separator: "\n").filter { $0.range(of: "creative commons|cc[ -]by|licen", options: [.regularExpression, .caseInsensitive]) != nil }
        report.append("| Video page | \(meta[3]) by \(meta[1]), \(Int(duration)) s, license field: \(meta[4]) |")
        report.append("| License text in description | \(licence.isEmpty ? "none found" : licence.joined(separator: " / ")) |")
        XCTAssertTrue(meta[1].contains("Blender"), meta[1])

        var saved: [URL] = []
        for link in ["https://www.youtube.com/watch?v=\(id)", "https://youtu.be/\(id)?si=share",
                     "https://music.youtube.com/watch?v=\(id)&feature=share"] {
            let before = try leftovers()
            var values: [Double] = []
            let file: URL
            do {
                file = try await YouTubeVideo(link).convert(tools: tools, downloads: downloads) { values.append($0) }
            } catch {
                if error.localizedDescription.hasPrefix("YouTube is refusing") {
                    block(link, error.localizedDescription)
                    continue
                }
                report.append("| \(link) | FAILED: \(error.localizedDescription) |")
                XCTFail("\(link): \(error.localizedDescription)")
                continue
            }
            saved.append(file)
            XCTAssertEqual(try leftovers(), before, "temporary files left behind")
            XCTAssertGreaterThan(values.count, 1)
            XCTAssertEqual(values.last, 1)
            let (_, probe) = try run(tools, "ffprobe", ["-v", "error", "-show_entries", "stream=codec_name:format=duration:format_tags=artist,title",
                                                        "-of", "default=nw=1", file.path])
            let (decodeStatus, decodeErrors) = try run(tools, "ffmpeg", ["-v", "error", "-i", file.path, "-f", "null", "-"])
            let fields = Dictionary(probe.split(separator: "\n").compactMap { line -> (String, String)? in
                let pair = line.split(separator: "=", maxSplits: 1).map(String.init)
                return pair.count == 2 ? (pair[0], pair[1]) : nil
            }) { first, _ in first }
            let seconds = Double(fields["duration"] ?? "") ?? 0
            let tags = try SongMetadata(file: file)
            XCTAssertEqual(fields["codec_name"], "mp3", probe)
            XCTAssertEqual(decodeStatus, 0, decodeErrors)
            XCTAssertEqual(decodeErrors, "")
            XCTAssertEqual(seconds, duration, accuracy: 2)
            XCTAssertEqual(tags.title, meta[3])
            XCTAssertEqual(tags.artist, meta[1])
            let size = (try file.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? 0) / 1000
            report.append("| \(link) | PASSED: \(file.lastPathComponent), \(size) KB, mp3, \(seconds) s, artist \(tags.artist), "
                          + "title \(tags.title), \(values.count) progress updates, decoded without errors |")
        }
        XCTAssertEqual(Set(saved.map(\.lastPathComponent)).count, saved.count, "duplicate names")
        guard let first = saved.first else { throw XCTSkip("BLOCKED by YouTube") }

        let before = try leftovers()
        let started = expectation(description: "progress")
        started.assertForOverFulfill = false
        let job = Task { try await YouTubeVideo("https://youtu.be/\(id)").convert(tools: tools, downloads: downloads) { _ in started.fulfill() } }
        await fulfillment(of: [started], timeout: 120)
        job.cancel()
        do {
            _ = try await job.value
            XCTFail("Cancel did not stop the conversion")
        } catch is CancellationError {
        } catch {
            XCTFail("Cancel ended with \(error.localizedDescription)")
        }
        let (leftover, processes) = try run(URL(fileURLWithPath: "/usr/bin"), "pgrep", ["-fl", tools.path])
        XCTAssertNotEqual(leftover, 0, "still running: \(processes)")
        XCTAssertEqual(try leftovers(), before, "temporary files left behind")
        XCTAssertEqual(try files.contentsOfDirectory(atPath: downloads.path).count, saved.count)
        report.append("| Cancel during download | \(leftover != 0 ? "PASSED: stopped, no tool processes or temporary files left" : "FAILED") |")

        report.append("| Send to Player (simulated card) | PASSED: \(try sendToCard(first, saved, at: cardRoot)); existing song unchanged |")
    }
}
