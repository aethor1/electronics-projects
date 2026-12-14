import AppKit
import Darwin
import PlayerCore
import SwiftUI

@MainActor
struct SendToMP3App: App {
    @StateObject private var model = PlayerModel()

    var body: some Scene {
        WindowGroup("Send to MP3 Player") {
            ContentView(model: model)
                .frame(minWidth: 900, minHeight: 610)
        }
        .defaultSize(width: 1040, height: 680)
        .windowResizability(.contentMinSize)
    }
}

@main
enum Launcher {
    @MainActor
    static func main() {
        let arguments = CommandLine.arguments
        if arguments.count == 3, arguments[1] == "--render-pages" {
            do {
                try PageSnapshots.render(to: URL(fileURLWithPath: arguments[2], isDirectory: true))
            } catch {
                FileHandle.standardError.write(Data("Snapshot failed: \(error.localizedDescription)\n".utf8))
                exit(1)
            }
        } else {
            SendToMP3App.main()
        }
    }
}

@MainActor
private enum PageSnapshots {
    static func render(to output: URL) throws {
        let fm = FileManager.default
        try fm.createDirectory(at: output, withIntermediateDirectories: true)
        let root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        try fm.createDirectory(at: root, withIntermediateDirectories: false)
        defer { try? fm.removeItem(at: root) }
        try Data().write(to: root.appendingPathComponent(PlayerCard.marker))
        let info = root.appendingPathComponent("Player", isDirectory: true)
        try fm.createDirectory(at: info, withIntermediateDirectories: false)
        try Data("version=1.0.0\napps=chess:Chess,dots:Dots & Boxes\nmax_songs=512\nmax_playlists=50\nupdate=ok\n".utf8)
            .write(to: info.appendingPathComponent("info.txt"))
        let player = try PlayerCard(root: root)
        for filename in ["Laufey - Valentine.mp3", "Laufey - From The Start.mp3", "Beyoncé - Halo.mp3", "Édith Piaf - La Vie en rose.mp3"] {
            try Data([0xFF, 0xFB]).write(to: root.appendingPathComponent(filename))
        }
        let imported = try player.importSongs(
            ["Laufey - Valentine.mp3", "Laufey - From The Start.mp3", "Beyoncé - Halo.mp3", "Édith Piaf - La Vie en rose.mp3"]
                .map { root.appendingPathComponent($0) }
        )
        let name = try player.createPlaylist("Sunday Favorites")
        let state = try player.snapshot()
        if let list = state.playlists.first(where: { $0.id == name }) {
            try player.savePlaylist(list, paths: [imported[0].path, imported[2].path, imported[3].path])
        }
        _ = try player.createDeck(StarterDeck.name, cards: StarterDeck.cards)

        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        app.appearance = NSAppearance(named: .aqua)
        let size = NSSize(width: 1040, height: 680)
        let window = NSWindow(contentRect: NSRect(origin: .zero, size: size),
                              styleMask: [.borderless], backing: .buffered, defer: false)
        let model = PlayerModel(previewCard: player)
        for page in Page.allCases {
            let view = NSHostingView(rootView: ContentView(model: model, page: page)
                .frame(width: size.width, height: size.height))
            view.frame = NSRect(origin: .zero, size: size)
            window.contentView = view
            window.orderFront(nil)
            RunLoop.main.run(until: Date().addingTimeInterval(0.05))
            view.layoutSubtreeIfNeeded()
            window.displayIfNeeded()
            guard let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds) else {
                throw PlayerError.invalid("Could not render \(page.rawValue).")
            }
            view.cacheDisplay(in: view.bounds, to: bitmap)
            guard let png = bitmap.representation(using: .png, properties: [:]) else {
                throw PlayerError.invalid("Could not save \(page.rawValue).")
            }
            let slug = page.rawValue.lowercased().replacingOccurrences(of: " ", with: "-")
            try png.write(to: output.appendingPathComponent(slug + ".png"))
        }
        window.orderOut(nil)
    }
}
