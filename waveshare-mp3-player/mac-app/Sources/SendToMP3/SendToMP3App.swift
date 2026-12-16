import AppKit
import Darwin
import PlayerCore
import SwiftUI

@MainActor
struct SendToMP3App: App {
    @StateObject private var model = PlayerModel()
    @AppStorage("macAppearance") private var appearance = MacAppearance.system

    var body: some Scene {
        WindowGroup("MP3 Player") {
            ContentView(model: model)
                .frame(minWidth: 900, minHeight: 610)
                .preferredColorScheme(appearance.scheme)
                .onReceive(NotificationCenter.default.publisher(for: NSApplication.willTerminateNotification)) { _ in
                    model.converter.cancel()
                }
        }
        .defaultSize(width: 1040, height: 680)
        .windowResizability(.contentMinSize)
        .commands {
            CommandGroup(after: .toolbar) {
                AppearancePicker()
            }
        }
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
        try Data("version=1.0.0\napps=chess:Chess,dots:Dots & Boxes,four:Four in a Row,tictac:Tic-Tac-Toe,pong:Ping Pong,flappy:Flappy Note,snake:Snake,merge:2048,cards:Flashcards,geometry:Geometry,units:Units,moles:Moles,atoms:Atoms\nschool=cards,geometry,units,moles,atoms\nmax_songs=512\nmax_playlists=50\nupdate=ok\n".utf8)
            .write(to: info.appendingPathComponent("info.txt"))
        let player = try PlayerCard(root: root)
        let filenames = [
            "Laufey - Valentine.mp3", "Laufey - From The Start.mp3", "Beyoncé - Halo.mp3",
            "Arctic Monkeys - 505.mp3", "Bruno Mars - Treasure.mp3", "Olivia Rodrigo - Deja Vu.mp3",
            "Don Toliver - No Idea.mp3", "Malcolm Todd - Chest Pain.mp3"
        ]
        let files = filenames.map { root.appendingPathComponent($0) }
        for file in files { try Data([0xFF, 0xFB]).write(to: file) }
        let imported = try player.importSongs(files)
        let name = try player.createPlaylist("Sunday Favorites")
        let state = try player.snapshot()
        if let list = state.playlists.first(where: { $0.id == name }) {
            try player.savePlaylist(list, paths: [imported[0].path, imported[2].path, imported[3].path])
        }
        _ = try player.createArtistPlaylist("Laufey")
        _ = try player.createArtistPlaylist("Beyoncé")
        _ = try player.createDeck(StarterDeck.name, cards: StarterDeck.cards)

        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        app.appearance = NSAppearance(named: .aqua)
        let size = NSSize(width: 1040, height: 680)
        let window = NSWindow(contentRect: NSRect(origin: .zero, size: size),
                              styleMask: [.borderless], backing: .buffered, defer: false)
        let model = PlayerModel(previewCard: player)
        func capture(_ model: PlayerModel, _ page: Page, _ slug: String) throws {
            let view = NSHostingView(rootView: ContentView(model: model, page: page)
                .frame(width: size.width, height: size.height)
                .background(Color(nsColor: .windowBackgroundColor)))
            view.frame = NSRect(origin: .zero, size: size)
            window.contentView = view
            window.makeKeyAndOrderFront(nil)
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
            try png.write(to: output.appendingPathComponent(slug + ".png"))
        }
        try capture(PlayerModel(previewDisconnected: true), .playlists, "connect")
        try capture(PlayerModel(previewDisconnected: true), .youtube, "youtube-no-player")
        for page in Page.allCases {
            try capture(model, page, page.rawValue.lowercased().replacingOccurrences(of: " ", with: "-"))
        }
        model.selectedPlaylist = name
        try capture(model, .playlists, "playlist-editor")
        let states: [(YouTubeConverter.Stage, String)] = [
            (.downloading(0.42), "progress"),
            (.failed(YouTubeVideo.explain("ERROR: [youtube] YE7VzlLtp-4: Sign in to confirm you’re not a bot.")), "error"),
            (.finished(URL(fileURLWithPath: "/Downloads/Big Buck Bunny [YE7VzlLtp-4].mp3")), "saved")
        ]
        for (stage, slug) in states {
            model.converter.stage = stage
            try capture(model, .youtube, "youtube-\(slug)")
        }
        model.converter.stage = .idle
        app.appearance = NSAppearance(named: .darkAqua)
        model.selectedPlaylist = nil
        try capture(PlayerModel(previewDisconnected: true), .playlists, "connect-dark")
        try capture(PlayerModel(previewDisconnected: true), .youtube, "youtube-no-player-dark")
        for page in Page.allCases {
            try capture(model, page, page.rawValue.lowercased().replacingOccurrences(of: " ", with: "-") + "-dark")
        }
        model.selectedPlaylist = name
        try capture(model, .playlists, "playlist-editor-dark")
        for (stage, slug) in states {
            model.converter.stage = stage
            try capture(model, .youtube, "youtube-\(slug)-dark")
        }
        window.orderOut(nil)
    }
}
