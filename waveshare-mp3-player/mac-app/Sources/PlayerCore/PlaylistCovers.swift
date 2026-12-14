import CryptoKit
import Foundation
import ImageIO
import UniformTypeIdentifiers

public struct PlaylistCovers: Sendable {
    private let folder: URL

    public init(volume: URL, storage: URL = URL.applicationSupportDirectory) {
        let id = (try? volume.resourceValues(forKeys: [.volumeUUIDStringKey]))?.volumeUUIDString ?? volume.path
        folder = storage.appendingPathComponent("MP3 Player/Covers/\(Self.digest(id))", isDirectory: true)
    }

    private static func digest(_ value: String) -> String {
        SHA256.hash(data: Data(value.utf8)).map { String(format: "%02x", $0) }.joined()
    }

    public func file(_ playlist: String) -> URL {
        folder.appendingPathComponent(Self.digest(FATName.key(playlist)) + ".jpg")
    }

    public func save(_ image: URL, for playlist: String) throws {
        let options: [CFString: Any] = [
            kCGImageSourceCreateThumbnailFromImageAlways: true,
            kCGImageSourceCreateThumbnailWithTransform: true,
            kCGImageSourceThumbnailMaxPixelSize: 640
        ]
        let bytes = NSMutableData()
        guard image.isFileURL, let source = CGImageSourceCreateWithURL(image as CFURL, nil),
              let thumbnail = CGImageSourceCreateThumbnailAtIndex(source, 0, options as CFDictionary),
              let target = CGImageDestinationCreateWithData(bytes, UTType.jpeg.identifier as CFString, 1, nil) else {
            throw PlayerError.invalid("Choose a readable image, such as a JPEG, PNG or HEIC file.")
        }
        CGImageDestinationAddImage(target, thumbnail, nil)
        guard CGImageDestinationFinalize(target) else {
            throw PlayerError.invalid("Couldn’t convert this picture. Try another image.")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try (bytes as Data).write(to: file(playlist), options: .atomic)
    }

    public func remove(_ playlist: String) throws {
        let url = file(playlist)
        if FileManager.default.fileExists(atPath: url.path) { try FileManager.default.removeItem(at: url) }
    }

    public func rename(_ playlist: String, to newID: String) throws {
        let source = file(playlist)
        guard source != file(newID), FileManager.default.fileExists(atPath: source.path) else { return }
        try Data(contentsOf: source).write(to: file(newID), options: .atomic)
        try remove(playlist)
    }
}
