import Foundation

public struct YouTubeVideo: Equatable, Sendable {
    public let url: URL

    public init(_ link: String) throws {
        let parts = URLComponents(string: link.trimmingCharacters(in: .whitespacesAndNewlines))
        guard let parts, let host = parts.host?.lowercased(), ["http", "https"].contains(parts.scheme?.lowercased()),
              parts.user == nil, parts.password == nil, parts.port == nil,
              let site = ["youtube.com", "youtu.be"].first(where: { site in
                  host == site || ["www.", "m.", "music."].contains { host == $0 + site }
              }) else {
            throw PlayerError.invalid("Paste a full YouTube video link, starting with https://.")
        }
        let path = parts.path.split(separator: "/").map(String.init)
        var id: String?
        if site == "youtu.be" {
            id = path.first
        } else if path == ["watch"] {
            id = parts.queryItems?.first { $0.name == "v" }?.value
        } else if path.count == 2, ["shorts", "live", "embed", "v"].contains(path[0]) {
            id = path[1]
        }
        guard let id, id.wholeMatch(of: #/[A-Za-z0-9_\-]{11}/#) != nil,
              let url = URL(string: "https://\(host == "music.youtube.com" ? host : "www.youtube.com")/watch?v=\(id)") else {
            throw PlayerError.invalid(parts.queryItems?.contains { $0.name == "list" } == true
                ? "This link is a playlist. Open one video and paste its link."
                : "This link doesn’t point to one YouTube video. Open the video and paste its link.")
        }
        self.url = url
    }

    public func convert(tools: URL, downloads: URL = .downloadsDirectory, progress: (Double) -> Void) async throws -> URL {
        let fm = FileManager.default
        let staging = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        try fm.createDirectory(at: staging, withIntermediateDirectories: false)
        defer { try? fm.removeItem(at: staging) }
        let errors = staging.appendingPathComponent("errors.txt")
        try Data().write(to: errors)
        let errorLog = try FileHandle(forWritingTo: errors)
        defer { try? errorLog.close() }

        let output = Pipe()
        let process = Process()
        process.executableURL = tools.appendingPathComponent("yt-dlp")
        process.arguments = [
            "--ignore-config", "--js-runtimes", "deno", "--ffmpeg-location", tools.path,
            "--no-playlist", "--playlist-items", "1", "--match-filters", "!is_live",
            "-x", "--audio-format", "mp3", "--audio-quality", "0", "--embed-metadata",
            "--windows-filenames", "--encoding", "utf-8", "--progress", "--newline",
            "--print", "after_move:filepath", "-P", staging.path,
            "-o", "%(title).100B [%(id)s].%(ext)s", "--", url.absoluteString
        ]
        process.environment = ProcessInfo.processInfo.environment
            .merging(["PATH": "\(tools.path):/usr/bin:/bin"]) { _, new in new }
        process.currentDirectoryURL = staging
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = output
        process.standardError = errorLog
        try Task.checkCancellation()
        try process.run()

        var pending = Data()
        var finalPath = ""
        await withTaskCancellationHandler {
            while true {
                let chunk = output.fileHandleForReading.availableData
                if chunk.isEmpty { break }
                pending.append(chunk)
                while let end = pending.firstIndex(of: 0x0A) {
                    let line = String(decoding: pending[..<end], as: UTF8.self)
                    pending.removeSubrange(...end)
                    if line.hasPrefix("[download]") {
                        let words = line.split(separator: " ")
                        if words.count > 1, words[1].hasSuffix("%"), let percent = Double(words[1].dropLast()) {
                            progress(percent / 100)
                        }
                    } else if !line.isEmpty {
                        finalPath = line
                    }
                }
            }
        } onCancel: {
            if process.isRunning { process.interrupt() }
        }
        process.waitUntilExit()
        try Task.checkCancellation()
        guard process.terminationReason == .exit, process.terminationStatus == 0 else {
            let log = String(decoding: try Data(contentsOf: errors), as: UTF8.self)
            let lines = log.split(whereSeparator: \.isNewline)
            let detail = lines.last(where: { $0.hasPrefix("ERROR:") }) ?? lines.last
                ?? "yt-dlp stopped with code \(process.terminationStatus)."
            throw PlayerError.invalid(Self.explain(String(detail)))
        }

        let keys: Set<URLResourceKey> = [.isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey]
        let files = try fm.contentsOfDirectory(at: staging, includingPropertiesForKeys: Array(keys))
            .filter { $0.pathExtension.lowercased() == "mp3" }
        guard files.count == 1, let file = files.first,
              file.lastPathComponent == URL(fileURLWithPath: finalPath).lastPathComponent,
              let values = try? file.resourceValues(forKeys: keys),
              values.isRegularFile == true, values.isSymbolicLink == false, let size = values.fileSize, size > 0 else {
            throw PlayerError.invalid("No MP3 was created. If this is a live stream, wait until it ends and try again.")
        }

        let name = file.deletingPathExtension().lastPathComponent
        var target = downloads.appendingPathComponent(file.lastPathComponent)
        var copy = 2
        while true {
            do {
                try fm.moveItem(at: file, to: target)
                return target
            } catch CocoaError.fileWriteFileExists {
                target = downloads.appendingPathComponent("\(name) (\(copy)).mp3")
                copy += 1
            }
        }
    }

    public static func explain(_ detail: String) -> String {
        let text = detail.lowercased()
        let reasons: [([String], String)] = [
            (["not a bot", "http error 429", "rate-limited", "try again later"],
             "YouTube is refusing downloads from this internet connection right now. Wait an hour or so, then try again."),
            (["confirm your age", "age-restricted", "inappropriate for some users"],
             "This video is age-restricted, so it can’t be saved. Try a different video."),
            (["private video"], "This video is private, so it can’t be saved. Try a different video."),
            (["members-only", "members only", "join this channel"],
             "This video is only for channel members, so it can’t be saved. Try a different video."),
            (["in your country"], "This video isn’t available in your country. Try a different video."),
            (["premieres in", "live event will begin"],
             "This video hasn’t finished streaming yet. Try again after it ends."),
            (["no space left"], "Your Mac is out of storage. Free up some space, then try again."),
            (["urlopen error", "timed out", "connection", "network is unreachable", "failed to resolve", "nodename nor servname"],
             "Couldn’t reach YouTube. Check your internet connection, then try again."),
            (["requested format", "no video formats"],
             "YouTube didn’t offer the audio for this video. Try again later, or try a different video."),
            (["unavailable", "not available", "has been removed", "terminated"],
             "This video isn’t available anymore. Check the link, or try a different video.")
        ]
        return reasons.first { $0.0.contains(where: text.contains) }?.1
            ?? "Couldn’t save this video. Try again later, or try a different video.\n\nDetails: \(detail)"
    }
}
