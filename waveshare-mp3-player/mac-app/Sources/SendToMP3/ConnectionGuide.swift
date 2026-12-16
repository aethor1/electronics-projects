import AppKit
import SwiftUI

struct ConnectionGuide: View {
    let convert: () -> Void

    var body: some View {
        VStack(spacing: 23) {
            VStack(spacing: 8) {
                Equalizer().padding(.bottom, 4)
                Text("Connect your MP3 player")
                    .font(.system(size: 32, weight: .heavy, design: .rounded))
                    .accessibilityAddTraits(.isHeader)
                Text("Plug it into your Mac with a USB-C data cable, then wake the screen.")
                    .font(.title3).foregroundStyle(.secondary)
            }
            HStack(alignment: .top, spacing: 32) {
                step("play", 1, .grape, "Tap Add", "It’s in the bottom row.", target: CGRect(x: 146, y: 273, width: 44, height: 45))
                step("add", 2, .punch, "Tap USB drive", "Choose the Mac or PC option.", target: CGRect(x: 6, y: 106, width: 228, height: 70))
                step("usb", 3, .lagoon, "Stay on this screen", "Your library opens automatically.")
            }
            HStack(spacing: 18) {
                Text("If your Mac asks to access the player, click Allow.")
                    .foregroundStyle(.secondary)
                Button(action: convert) { Label("Make an MP3 without the player", systemImage: "waveform") }
            }
        }
        .padding(20)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(
            LinearGradient(colors: [Color.grape.opacity(0.16), Color.punch.opacity(0.055), Color.mango.opacity(0.10)],
                           startPoint: .topLeading, endPoint: .bottomTrailing)
        )
    }

    private func step(_ file: String, _ number: Int, _ color: Color, _ title: String, _ hint: String, target: CGRect? = nil) -> some View {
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
                    .shadow(color: color.opacity(0.24), radius: 12, y: 6)
                    .accessibilityHidden(true)
                    .padding(.bottom, 10)
            }
            HStack(spacing: 8) {
                Text("\(number)")
                    .font(.system(.body, design: .rounded).weight(.heavy))
                    .foregroundStyle(Color.midnight)
                    .frame(width: 24, height: 24)
                    .background(color.opacity(0.48), in: Circle())
                    .background(.white, in: Circle())
                Text(title).font(.system(.title3, design: .rounded).weight(.bold))
            }
            Text(hint).foregroundStyle(.secondary)
        }
        .multilineTextAlignment(.center)
        .frame(width: 240)
        .accessibilityElement(children: .combine)
    }
}
