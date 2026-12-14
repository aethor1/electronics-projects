import AppKit
import SwiftUI

enum Artwork {
    static let folder: URL = {
        if Bundle.main.bundleURL.pathExtension == "app", let url = Bundle.main.resourceURL { return url }
        return URL(fileURLWithPath: #filePath).deletingLastPathComponent().appendingPathComponent("Resources")
    }()
}

struct ConnectionGuide: View {
    var body: some View {
        VStack(spacing: 26) {
            VStack(spacing: 8) {
                Text("Connect your MP3 player").font(.largeTitle.bold()).accessibilityAddTraits(.isHeader)
                Text("Plug it into your Mac with a USB-C data cable, then wake the screen.")
                    .font(.title3).foregroundStyle(.secondary)
            }
            HStack(alignment: .top, spacing: 32) {
                step("play", "1. Tap Add", "It’s in the bottom row.", target: CGRect(x: 146, y: 273, width: 44, height: 45))
                step("add", "2. Tap USB drive", "Choose the Mac or PC option.", target: CGRect(x: 6, y: 106, width: 228, height: 70))
                step("usb", "3. Stay on this screen", "Your library opens automatically.")
            }
            Text("If your Mac asks to access the player, click Allow.")
                .foregroundStyle(.secondary)
        }
        .padding(20)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    private func step(_ file: String, _ title: String, _ hint: String, target: CGRect? = nil) -> some View {
        VStack(spacing: 8) {
            if let image = NSImage(contentsOf: Artwork.folder.appendingPathComponent("Connect/\(file).png")) {
                Image(nsImage: image)
                    .resizable()
                    .frame(width: 204, height: 272)
                    .clipShape(RoundedRectangle(cornerRadius: 12))
                    .overlay(alignment: .topLeading) {
                        if let target {
                            RoundedRectangle(cornerRadius: 9)
                                .strokeBorder(Color.yellow, lineWidth: 2.5)
                                .frame(width: target.width * 0.85, height: target.height * 0.85)
                                .offset(x: target.minX * 0.85, y: target.minY * 0.85)
                        }
                    }
                    .shadow(color: .black.opacity(0.15), radius: 8, y: 4)
                    .accessibilityHidden(true)
                    .padding(.bottom, 10)
            }
            Text(title).font(.title3.bold())
            Text(hint).foregroundStyle(.secondary)
        }
        .multilineTextAlignment(.center)
        .frame(width: 240)
        .accessibilityElement(children: .combine)
    }
}
