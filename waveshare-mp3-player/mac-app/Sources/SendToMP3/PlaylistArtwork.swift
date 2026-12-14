import AppKit
import SwiftUI

enum Artwork {
    static let folder: URL = {
        if Bundle.main.bundleURL.pathExtension == "app", let url = Bundle.main.resourceURL { return url }
        return URL(fileURLWithPath: #filePath).deletingLastPathComponent().appendingPathComponent("Resources")
    }()
}

struct PlaylistArtwork: View {
    let name: String
    var custom: URL? = nil

    private static let photos: [URL] = {
        let directory = Artwork.folder.appendingPathComponent("Artists")
        return ((try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: nil)) ?? [])
            .filter { ["jpg", "png"].contains($0.pathExtension.lowercased()) }
    }()

    private var artistImage: NSImage? {
        guard let url = Self.photos.first(where: {
            $0.deletingPathExtension().lastPathComponent.caseInsensitiveCompare(name) == .orderedSame
        }) else { return nil }
        return NSImage(contentsOf: url)
    }

    var body: some View {
        Rectangle().fill(.clear).aspectRatio(1, contentMode: .fit)
            .overlay {
                if let custom, let cover = NSImage(contentsOf: custom) {
                    Image(nsImage: cover).resizable().scaledToFill()
                } else if let artistImage {
                    GeometryReader { bounds in
                        Image(nsImage: artistImage).resizable().scaledToFill()
                            .frame(width: bounds.size.width, height: bounds.size.height,
                                   alignment: ["olivia rodrigo", "malcolm todd", "bruno mars"].contains(name.lowercased()) ? .top : .center)
                    }
                } else if name.caseInsensitiveCompare("marQ") == .orderedSame {
                    AsyncImage(url: URL(string: "https://is1-ssl.mzstatic.com/image/thumb/AMCArtistImages211/v4/3e/5e/ab/3e5eabac-b329-6c20-8ede-110e483c5922/file_cropped.png/486x486bb.png")) { image in
                        image.resizable().scaledToFill()
                    } placeholder: { placeholder }
                } else {
                    placeholder
                }
            }
            .clipShape(RoundedRectangle(cornerRadius: 10, style: .continuous))
            .accessibilityHidden(true)
    }

    private var placeholder: some View {
        let colors: [Color] = [.grape, .punch, .lagoon, .indigo, .pink, .mango]
        let index = name.utf8.reduce(0) { $0 + Int($1) } % colors.count
        return colors[index]
            .overlay {
                VStack(spacing: 0) {
                    Color.white.opacity(0.68)
                    Color.punch
                    Color.grape
                }
                .scaleEffect(x: 1.6, y: 0.38)
                .rotationEffect(.degrees(-25))
            }
            .overlay { RecordArt(color: colors[(index + 2) % colors.count]).scaleEffect(0.77) }
    }
}
