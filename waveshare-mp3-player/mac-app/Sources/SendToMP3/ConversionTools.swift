import CryptoKit
import Darwin
import Foundation
import PlayerCore

enum ConversionTools {
    private struct Tool {
        let name: String
        let path: String
        let digest: String
        let installedDigest: String

        init(_ name: String, _ path: String, _ digest: String, unpacked: String? = nil) {
            self.name = name
            self.path = path
            self.digest = digest
            installedDigest = unpacked ?? digest
        }

        func matches(_ url: URL) -> Bool {
            guard let values = try? url.resourceValues(forKeys: [.isRegularFileKey, .isSymbolicLinkKey, .isExecutableKey]),
                  values.isRegularFile == true, values.isSymbolicLink == false, values.isExecutable == true,
                  let hash = try? ConversionTools.hash(url) else { return false }
            return hash == installedDigest
        }
    }

    private static let downloader =
        Tool("yt-dlp", "yt-dlp/yt-dlp/releases/download/2026.12.12/yt-dlp_macos",
             "1f5896e8d8f6a29c97ce1b9831923284cbe852d086a52b9d7286065e5bbed619")

    #if arch(arm64)
    private static let tools: [Tool] = [downloader,
        Tool("deno", "denoland/deno/releases/download/v2.9.9/deno-aarch64-apple-darwin.zip",
             "09a92f9c78ae8f6215631156dd5585f038aa81f9e20d185d6f8a7dcfe925e17f",
             unpacked: "ae2721a7c8ab143131475fe3c28f36ac8b8a0fc0570821cb441e39e2f9e7f98d"),
        Tool("ffmpeg", "eugeneware/ffmpeg-static/releases/download/b6.1.1/ffmpeg-darwin-arm64.gz",
             "8923876afa8db5585022d7860ec7e589af192f441c56793971276d450ed3bbfa",
             unpacked: "a90e3db6a3fd35f6074b013f948b1aa45b31c6375489d39e572bea3f18336584"),
        Tool("ffprobe", "eugeneware/ffmpeg-static/releases/download/b6.1.1/ffprobe-darwin-arm64.gz",
             "d986a8ec7b030899fe66a8a288ed809a3543338705a3ce178cfb85869c5d80be",
             unpacked: "bb2db6f5d8cef919da12fbf592119a987202a8c060a886f3cab091f9cab90b64")
    ]
    #else
    private static let tools: [Tool] = [downloader,
        Tool("deno", "denoland/deno/releases/download/v2.9.9/deno-x86_64-apple-darwin.zip",
             "a9b39ef1fb1839eb3a5c37573f3967ce43be4ea0cc0592cacec7a924b2f9e6cb",
             unpacked: "020cfa102189d8da4f8d4f0b74490edec1d8211033a55af2eba144740b51a9f1"),
        Tool("ffmpeg", "eugeneware/ffmpeg-static/releases/download/b6.1.1/ffmpeg-darwin-x64.gz",
             "929b375c1182d956c51f7ac25e0b2b0411fb01f6f407aa15c9758efeb4242106",
             unpacked: "ebdddc936f61e14049a2d4b549a412b8a40deeff6540e58a9f2a2da9e6b18894"),
        Tool("ffprobe", "eugeneware/ffmpeg-static/releases/download/b6.1.1/ffprobe-darwin-x64.gz",
             "d4da574d6e2e197bd259b47d69cf262df9e312af24ad960444f6d806d3d4c186",
             unpacked: "fa3add0ce901f7241abe0dfc0155d958fc834aca3f8ce61f87cc712ae669c1e0")
    ]
    #endif

    static func prepare() async throws -> URL {
        let directory = URL.applicationSupportDirectory.appendingPathComponent("MP3 Player/Converter", isDirectory: true)
        try await prepare(in: directory)
        return directory
    }

    static func prepare(in directory: URL) async throws {
        let fm = FileManager.default
        try fm.createDirectory(at: directory, withIntermediateDirectories: true)
        for tool in tools {
            try Task.checkCancellation()
            let destination = directory.appendingPathComponent(tool.name)
            if tool.matches(destination) { continue }
            let url = URL(string: "https://github.com/" + tool.path)!
            let (file, response) = try await URLSession.shared.download(from: url)
            defer { try? fm.removeItem(at: file) }
            guard (response as? HTTPURLResponse)?.statusCode == 200, try hash(file) == tool.digest else {
                throw PlayerError.invalid("Couldn’t verify \(tool.name). Check your connection and try again.")
            }
            let work = directory.appendingPathComponent(UUID().uuidString, isDirectory: true)
            try fm.createDirectory(at: work, withIntermediateDirectories: false)
            defer { try? fm.removeItem(at: work) }
            let binary = work.appendingPathComponent(tool.name)
            switch url.pathExtension {
            case "zip":
                try unpack("/usr/bin/ditto", ["-x", "-k", file.path, work.path])
            case "gz":
                let archive = binary.appendingPathExtension("gz")
                try fm.moveItem(at: file, to: archive)
                try unpack("/usr/bin/gunzip", [archive.path])
            default:
                try fm.moveItem(at: file, to: binary)
            }
            try fm.setAttributes([.posixPermissions: 0o755], ofItemAtPath: binary.path)
            guard tool.matches(binary) else {
                throw PlayerError.invalid("Couldn’t verify \(tool.name). Check your connection and try again.")
            }
            guard rename(binary.path, destination.path) == 0 else {
                throw PlayerError.invalid("Couldn’t install \(tool.name) on this Mac. Check available space.")
            }
        }
    }

    private static func hash(_ url: URL) throws -> String {
        let data = try Data(contentsOf: url, options: .mappedIfSafe)
        return SHA256.hash(data: data).map { String(format: "%02x", $0) }.joined()
    }

    private static func unpack(_ executable: String, _ args: [String]) throws {
        let job = Process()
        job.executableURL = URL(fileURLWithPath: executable)
        job.arguments = args
        try job.run()
        job.waitUntilExit()
        guard job.terminationStatus == 0 else { throw PlayerError.invalid("Couldn’t unpack the converter.") }
    }
}
