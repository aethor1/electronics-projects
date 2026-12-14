import Foundation

public protocol MusicSource {
    func finishedMP3s(in folder: URL) async throws -> [URL]
}

public struct SongMetadata: Equatable {
    public let artist: String
    public let title: String

    public init(file: URL) throws {
        let name = file.deletingPathExtension().lastPathComponent
        let split = name.range(of: " - ")
        let handle = try FileHandle(forReadingFrom: file)
        defer { try? handle.close() }
        var values: [String: String] = [:]
        if let header = try handle.read(upToCount: 10), header.count == 10,
           header.prefix(3) == Data([73, 68, 51]),
           (2...4).contains(header[3]),
           let size = Self.integer(Array(header[6..<10]), synchsafe: true),
           size <= 16 * 1024 * 1024,
           let body = try handle.read(upToCount: size), body.count == size {
            values = Self.frames(Array(body), version: Int(header[3]), flags: header[5])
        }
        artist = values["artist"] ?? split.flatMap { Self.clean(String(name[..<$0.lowerBound])) } ?? "Unknown Artist"
        title = values["title"] ?? split.flatMap { Self.clean(String(name[$0.upperBound...])) } ?? name
    }

    private static func integer(_ bytes: [UInt8], synchsafe: Bool = false) -> Int? {
        guard !synchsafe || bytes.allSatisfy({ $0 < 128 }) else { return nil }
        return bytes.reduce(0) { ($0 << (synchsafe ? 7 : 8)) | Int($1) }
    }

    private static func deunsync(_ bytes: [UInt8]) -> [UInt8] {
        bytes.enumerated().compactMap { index, byte in
            byte == 0 && index > 0 && bytes[index - 1] == 255 ? nil : byte
        }
    }

    private static func frames(_ raw: [UInt8], version: Int, flags: UInt8) -> [String: String] {
        if version == 2 && flags & 0x40 != 0 { return [:] }
        let bytes = version < 4 && flags & 0x80 != 0 ? deunsync(raw) : raw
        var index = 0
        if version >= 3 && flags & 0x40 != 0 {
            guard bytes.count >= 4,
                  let size = integer(Array(bytes[0..<4]), synchsafe: version == 4) else { return [:] }
            index = version == 3 ? size + 4 : size
            guard index >= 6 else { return [:] }
        }
        let idSize = version == 2 ? 3 : 4
        let headerSize = version == 2 ? 6 : 10
        let sizeWidth = version == 2 ? 3 : 4
        var result: [String: String] = [:]
        while index + headerSize <= bytes.count, bytes[index] != 0, result.count < 2 {
            let id = String(decoding: bytes[index..<(index + idSize)], as: UTF8.self)
            guard let length = integer(Array(bytes[(index + idSize)..<(index + idSize + sizeWidth)]), synchsafe: version == 4),
                  length > 0, length <= bytes.count - index - headerSize else { break }
            let format: UInt8 = version == 2 ? 0 : bytes[index + 9]
            let start = index + headerSize
            index = start + length
            let key: String
            switch id {
            case "TP1", "TPE1": key = "artist"
            case "TT2", "TIT2": key = "title"
            default: continue
            }
            if version == 3 && format & 0xC0 != 0 || version == 4 && format & 0x0C != 0 { continue }
            var payload = Array(bytes[start..<index])
            if version == 4 && (format & 0x02 != 0 || flags & 0x80 != 0) { payload = deunsync(payload) }
            let grouping = (version == 3 && format & 0x20 != 0) || (version == 4 && format & 0x40 != 0)
            let prefix = (grouping ? 1 : 0) + (version == 4 && format & 0x01 != 0 ? 4 : 0)
            if let value = decode(Array(payload.dropFirst(prefix))) { result[key] = value }
        }
        return result
    }

    private static func decode(_ bytes: [UInt8]) -> String? {
        guard let kind = bytes.first else { return nil }
        let payload = Array(bytes.dropFirst())
        let encoding: String.Encoding
        switch kind {
        case 0: encoding = .isoLatin1
        case 1: encoding = .utf16
        case 2: encoding = .utf16BigEndian
        case 3: encoding = .utf8
        default: return nil
        }
        let decoded = String(data: Data(payload), encoding: encoding)
        return decoded.flatMap { clean(String($0.prefix { $0 != "\0" })) }
    }

    private static func clean(_ text: String) -> String? {
        let result = text.trimmingCharacters(in: .whitespacesAndNewlines)
        return result.isEmpty ? nil : result
    }
}
