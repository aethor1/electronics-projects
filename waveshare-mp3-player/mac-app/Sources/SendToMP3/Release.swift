import AppKit
import Darwin
import Foundation
import PlayerCore

struct MP3Release: Decodable, Sendable {
    struct Asset: Decodable, Sendable {
        let name: String
        let browser_download_url: URL
    }

    let tag_name: String
    let draft: Bool
    let prerelease: Bool
    let assets: [Asset]
    var version: Version? { Updates.version(tag: tag_name) }

    func asset(_ name: String) throws -> URL {
        guard let url = assets.first(where: { $0.name == name })?.browser_download_url,
              url.scheme == "https", url.host == "github.com",
              url.path == "/aethor1/electronics-projects/releases/download/\(tag_name)/\(name)" else {
            throw PlayerError.invalid("This update is missing \(name). Please tell the owner.")
        }
        return url
    }
}

enum ReleaseService {
    static var installedVersion: Version? {
        (Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String).flatMap(Version.init)
    }

    static func latest(session: URLSession = .shared) async throws -> MP3Release? {
        var next: URL? = URL(string: "https://api.github.com/repos/aethor1/electronics-projects/releases?per_page=100")
        var latest: MP3Release?
        while let page = next {
            var request = URLRequest(url: page, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 30)
            request.setValue("application/vnd.github+json", forHTTPHeaderField: "Accept")
            request.setValue("2022-11-28", forHTTPHeaderField: "X-GitHub-Api-Version")
            let (data, response) = try await session.data(for: request)
            let http = try requireSuccess(response)
            for release in try JSONDecoder().decode([MP3Release].self, from: data) where !release.draft && !release.prerelease {
                guard let version = release.version else { continue }
                if let current = latest?.version, current >= version { continue }
                latest = release
            }
            next = http.value(forHTTPHeaderField: "Link")?.split(separator: ",").compactMap { link -> URL? in
                guard link.contains("rel=\"next\""),
                      let start = link.firstIndex(of: "<"), let end = link.firstIndex(of: ">"), start < end,
                      let url = URL(string: String(link[link.index(after: start)..<end])),
                      url.scheme == "https", url.host == "api.github.com" else { return nil }
                return url
            }.first
        }
        return latest
    }

    static func firmware(_ release: MP3Release) async throws -> (Data, FirmwareManifest) {
        let metadata = try await downloadData(release.asset("firmware.txt"), maximum: 1024)
        guard let text = String(data: metadata, encoding: .utf8) else {
            throw PlayerError.invalid("The firmware download has an unreadable update description.")
        }
        let manifest = try FirmwareManifest(text)
        guard manifest.version == release.version else {
            throw PlayerError.invalid("The firmware download version does not match the release. Please tell the owner.")
        }
        let image = try await downloadData(release.asset("firmware.bin"), maximum: manifest.size)
        return (image, manifest)
    }

    static func prepareApp(_ release: MP3Release, installed: URL, bundleID: String) async throws -> URL {
        let fm = FileManager.default
        guard installed.pathExtension == "app",
              fm.isWritableFile(atPath: installed.deletingLastPathComponent().path) else {
            throw PlayerError.invalid("Move MP3 Player to the Applications folder in your home folder, open it there, then try again.")
        }
        let destination = try fm.url(for: .itemReplacementDirectory, in: .userDomainMask,
                                     appropriateFor: installed, create: true)
        do {
            let (temporary, response) = try await URLSession.shared.download(from: release.asset("MP3-Player.zip"))
            defer { try? fm.removeItem(at: temporary) }
            _ = try requireSuccess(response)
            let zip = destination.appendingPathComponent("Update.zip")
            try fm.moveItem(at: temporary, to: zip)
            let extracted = destination.appendingPathComponent("Extracted", isDirectory: true)
            try fm.createDirectory(at: extracted, withIntermediateDirectories: false)
            try run("/usr/bin/unzip", ["-tq", zip.path], failure: "The app download is damaged. Try downloading it again.")
            try run("/usr/bin/ditto", ["-x", "-k", zip.path, extracted.path], failure: "The app download could not be opened.")
            let candidate = extracted.appendingPathComponent("MP3 Player.app", isDirectory: true)
            guard let bundle = Bundle(url: candidate), bundle.bundleIdentifier == bundleID,
                  let executable = bundle.executableURL, fm.isExecutableFile(atPath: executable.path),
                  let version = bundle.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String,
                  let parsed = Version(version), parsed == release.version,
                  try candidate.resourceValues(forKeys: [.isSymbolicLinkKey]).isSymbolicLink == false else {
                throw PlayerError.invalid("This download is not the expected Mac app. Please tell the owner.")
            }
            try run("/usr/bin/codesign", ["--verify", "--strict", candidate.path], failure: "The app download failed its signature check.")
            return candidate
        } catch {
            try? fm.removeItem(at: destination)
            throw error
        }
    }

    static func swapApp(_ installed: URL, with replacement: URL) throws {
        guard renamex_np(installed.path, replacement.path, UInt32(RENAME_SWAP)) == 0 else {
            let failure = NSError(domain: NSPOSIXErrorDomain, code: Int(errno))
            throw NSError(
                domain: "SendToMP3.Update", code: failure.code,
                userInfo: [NSLocalizedDescriptionKey: "The Mac could not replace the app. Open it from Applications and try again.",
                           NSUnderlyingErrorKey: failure]
            )
        }
    }

    private static func downloadData(_ url: URL, maximum: Int) async throws -> Data {
        let (file, response) = try await URLSession.shared.download(from: url)
        defer { try? FileManager.default.removeItem(at: file) }
        _ = try requireSuccess(response)
        let handle = try FileHandle(forReadingFrom: file)
        defer { try? handle.close() }
        guard let data = try handle.read(upToCount: maximum + 1), data.count <= maximum else {
            throw PlayerError.invalid("The firmware download is a different size than expected.")
        }
        return data
    }

    private static func requireSuccess(_ response: URLResponse) throws -> HTTPURLResponse {
        guard let http = response as? HTTPURLResponse else { throw URLError(.badServerResponse) }
        guard (200..<300).contains(http.statusCode) else {
            throw NSError(domain: "GitHub", code: http.statusCode,
                          userInfo: [NSLocalizedDescriptionKey: "GitHub could not provide the update (\(http.statusCode)). Try again later."])
        }
        return http
    }

    private static func run(_ executable: String, _ arguments: [String], failure: String) throws {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: executable)
        process.arguments = arguments
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        try process.run()
        process.waitUntilExit()
        guard process.terminationStatus == 0 else {
            throw NSError(domain: executable, code: Int(process.terminationStatus),
                          userInfo: [NSLocalizedDescriptionKey: failure])
        }
    }
}
