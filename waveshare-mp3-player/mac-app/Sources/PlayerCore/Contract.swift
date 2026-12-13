import Foundation
import CryptoKit

public enum PlayerError: LocalizedError {
    case disconnected, invalid(String), exists(String), limit(String)

    public var errorDescription: String? {
        switch self {
        case .disconnected: return "The player disconnected. Plug it in and choose Add > USB drive, then try again."
        case let .invalid(message), let .exists(message), let .limit(message): return message
        }
    }
}

func fields(_ text: String) -> [String: String] {
    var result: [String: String] = [:]
    for line in text.split(whereSeparator: \.isNewline) {
        let pair = line.split(separator: "=", maxSplits: 1, omittingEmptySubsequences: false)
        if pair.count == 2 {
            result[String(pair[0]).trimmingCharacters(in: CharacterSet(charactersIn: "\u{FEFF}"))] =
                String(pair[1]).trimmingCharacters(in: .whitespaces)
        }
    }
    return result
}

public struct Version: Comparable, CustomStringConvertible, Sendable {
    private let numbers: [Int]

    public init?(_ text: String) {
        let parts = text.split(separator: ".", omittingEmptySubsequences: false)
        let values = parts.compactMap { part -> Int? in
            guard !part.isEmpty, part.utf8.allSatisfy({ (48...57).contains($0) }) else { return nil }
            return Int(part)
        }
        guard parts.count == 3, values.count == 3 else { return nil }
        numbers = values
    }

    public var description: String { numbers.map(String.init).joined(separator: ".") }
    public static func < (lhs: Self, rhs: Self) -> Bool {
        lhs.numbers.lexicographicallyPrecedes(rhs.numbers)
    }
}

public struct Game: Identifiable, Equatable, Sendable {
    public let id: String
    public let name: String
}

public struct PlayerInfo: Sendable {
    public let version: Version?
    public let games: [Game]
    public let maxSongs: Int
    public let maxPlaylists: Int
    public let update: String

    public init(_ text: String = "") {
        let values = fields(text)
        version = values["version"].flatMap(Version.init)
        var seen = Set<String>()
        games = (values["apps"] ?? "").split(separator: ",").compactMap {
            let pair = $0.split(separator: ":", maxSplits: 1)
            guard pair.count == 2, seen.insert(String(pair[0])).inserted else { return nil }
            return Game(id: String(pair[0]), name: String(pair[1]))
        }
        maxSongs = max(1, values["max_songs"].flatMap(Int.init) ?? 512)
        maxPlaylists = max(1, values["max_playlists"].flatMap(Int.init) ?? 50)
        update = values["update"] ?? "none"
    }
}

public struct Settings: Sendable {
    public var queue: Bool
    public var delete: Bool
    public var apps: [String]?
    public var theme: Theme?

    public init(_ text: String = "") {
        let values = fields(text)
        queue = values["queue"] == "1"
        delete = values["delete"] == "1"
        apps = values["apps"].map { $0.split(separator: ",").map(String.init) }
        theme = Theme(fields: values)
    }

    public func text() -> String {
        var lines = ["queue=\(queue ? 1 : 0)", "delete=\(delete ? 1 : 0)"]
        if let apps { lines.append("apps=" + apps.joined(separator: ",")) }
        if let theme {
            lines += Theme.names.map { "color.\($0)=" + String(format: "%06X", theme[$0]) }
        }
        return lines.joined(separator: "\n") + "\n"
    }
}

public struct FirmwareManifest: Sendable {
    public let version: Version
    public let size: Int
    public let sha256: String

    public init(_ text: String) throws {
        let values = fields(text)
        guard let versionText = values["version"], versionText.utf8.count <= 20,
              let version = Version(versionText), let size = values["size"].flatMap(Int.init),
              (65_536...0x300000).contains(size), let sha = values["sha256"], sha.utf8.count == 64,
              sha.utf8.allSatisfy({ (48...57).contains($0) || (97...102).contains($0) }) else {
            throw PlayerError.invalid("The firmware download has an invalid update description.")
        }
        self.version = version
        self.size = size
        sha256 = sha
    }

    public func verify(_ bytes: Data) throws {
        guard bytes.count == size,
              SHA256.hash(data: bytes).map({ String(format: "%02x", $0) }).joined() == sha256 else {
            throw PlayerError.invalid("The firmware download is incomplete or damaged. Try downloading it again.")
        }
    }

    var text: String { "version=\(version)\nsize=\(size)\nsha256=\(sha256)\n" }
}
