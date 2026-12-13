import AppKit
import Combine
import PlayerCore
import SwiftUI
import UniformTypeIdentifiers

enum Page: String, CaseIterable, Identifiable {
    case playlists = "Playlists"
    case songs = "Songs"
    case flashcards = "Flashcards"
    case player = "Player"
    case updates = "Updates"
    case findMusic = "Find music"

    var id: Self { self }
    var icon: String {
        switch self {
        case .playlists: return "music.note.list"
        case .songs: return "music.note"
        case .flashcards: return "rectangle.on.rectangle"
        case .player: return "ipod"
        case .updates: return "arrow.down.circle"
        case .findMusic: return "magnifyingglass"
        }
    }
}

@MainActor
struct ContentView: View {
    @ObservedObject var model: PlayerModel
    @State var page: Page = .playlists
    private let timer = Timer.publish(every: 2, on: .main, in: .common).autoconnect()

    var body: some View {
        HStack(spacing: 0) {
            sidebar
            Divider()
            VStack(alignment: .leading, spacing: 16) {
                Text(page.rawValue).font(.largeTitle.weight(.semibold)).accessibilityAddTraits(.isHeader)
                if page != .updates && page != .findMusic && model.data == nil {
                    disconnected
                } else {
                    currentPage
                }
                feedback
            }
            .padding(24)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        }
        .onAppear {
            model.refreshConnection()
            if page == .updates && !model.checkedUpdates { model.checkUpdates() }
        }
        .onReceive(timer) { _ in model.refreshConnection() }
        .onChange(of: page) { newPage in
            if newPage == .updates && !model.checkedUpdates { model.checkUpdates() }
        }
    }

    private var sidebar: some View {
        VStack(alignment: .leading, spacing: 6) {
            Text("MP3 Player")
                .font(.headline)
                .padding(.bottom, 10)
            ForEach(Page.allCases) { item in
                Button { page = item } label: {
                    Label(item.rawValue, systemImage: item.icon)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.horizontal, 9)
                        .padding(.vertical, 8)
                        .background(page == item ? Color.accentColor.opacity(0.18) : Color.clear,
                                    in: RoundedRectangle(cornerRadius: 7))
                }
                .buttonStyle(.plain)
                .accessibilityAddTraits(page == item ? .isSelected : [])
            }
            Spacer()
            Divider()
            Label(model.card == nil ? "Player disconnected" : "Player connected",
                  systemImage: model.card == nil ? "externaldrive.badge.xmark" : "externaldrive.fill")
                .font(.caption.weight(.medium))
            if model.card != nil {
                HStack {
                    Button("Eject") { model.eject() }.keyboardShortcut("e", modifiers: .command)
                    Button { model.reload() } label: { Image(systemName: "arrow.clockwise") }
                        .help("Refresh player")
                        .accessibilityLabel("Refresh player")
                }
                .disabled(model.busy != nil)
            }
        }
        .padding(16)
        .frame(width: 182)
        .background(.regularMaterial)
    }

    @ViewBuilder private var currentPage: some View {
        switch page {
        case .playlists: PlaylistsPage(model: model)
        case .songs: SongsPage(model: model)
        case .flashcards: FlashcardsPage(model: model)
        case .player:
            if let data = model.data {
                PlayerPage(model: model, data: data)
                    .id((model.card?.root.path ?? "") + "\n" + data.settings.text())
            }
        case .updates: UpdatesPage(model: model)
        case .findMusic: FindMusicPage()
        }
    }

    private var disconnected: some View {
        VStack(alignment: .leading, spacing: 12) {
            Image(systemName: "cable.connector").font(.system(size: 32)).foregroundStyle(.secondary)
            Text(model.card == nil ? "Connect your player" : "Could not read the player").font(.title2.bold())
            if model.card == nil {
                Text("Plug the player into your Mac, then choose Add > USB drive on the player.")
            } else {
                Button("Try Again") { model.reload() }
            }
        }
        .frame(maxHeight: .infinity, alignment: .center)
    }

    @ViewBuilder private var feedback: some View {
        if let busy = model.busy {
            HStack(spacing: 10) {
                ProgressView().controlSize(.small)
                Text(busy + "…")
                if model.card != nil { Text("Keep the player plugged in.").foregroundStyle(.secondary) }
            }
        } else if let problem = model.problem {
            HStack {
                Label(problem.message, systemImage: "exclamationmark.circle")
                    .fixedSize(horizontal: false, vertical: true)
                Spacer()
                Button("Copy details") { model.copyDetails() }
            }
        } else if let status = model.status {
            Label(status, systemImage: "checkmark.circle")
                .fixedSize(horizontal: false, vertical: true)
        }
    }
}

@MainActor
struct FindMusicPage: View {
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Image(systemName: "music.note").font(.system(size: 32)).foregroundStyle(.secondary)
            Text("Find music is coming later.").font(.title2.weight(.semibold))
            Text("To add MP3s you already have, go to Songs.").foregroundStyle(.secondary)
        }
        .frame(maxHeight: .infinity, alignment: .center)
    }
}

struct NamePrompt: Identifiable {
    let id = UUID()
    let title: String
    let initial: String
    let save: (String) -> Void
}

struct DeletePrompt: Identifiable {
    let id = UUID()
    let title: String
    let message: String
    let delete: () -> Void
}

@MainActor
struct NameEditor: View {
    @Environment(\.dismiss) private var dismiss
    @FocusState private var focused: Bool
    @State private var name: String
    let prompt: NamePrompt

    init(_ prompt: NamePrompt) {
        self.prompt = prompt
        _name = State(initialValue: prompt.initial)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text(prompt.title).font(.headline)
            TextField("Name", text: $name).focused($focused)
            HStack {
                Spacer()
                Button("Cancel") { dismiss() }.keyboardShortcut(.cancelAction)
                Button("Save") {
                    prompt.save(name)
                    dismiss()
                }
                .keyboardShortcut(.defaultAction)
                .disabled(name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
            }
        }
        .padding(24)
        .frame(width: 360)
        .onAppear { focused = true }
    }
}

@MainActor
struct SongsPage: View {
    @ObservedObject var model: PlayerModel
    @State private var query = ""
    @State private var namePrompt: NamePrompt?
    @State private var deletePrompt: DeletePrompt?
    @State private var targeted = false

    private var grouped: [(key: String, value: [CardSong])] {
        let songs = model.data?.songs ?? []
        let results = songs.filter {
            query.isEmpty || $0.title.localizedCaseInsensitiveContains(query) || $0.artist.localizedCaseInsensitiveContains(query)
        }
        return Dictionary(grouping: results, by: \.artist).sorted {
            $0.key.localizedStandardCompare($1.key) == .orderedAscending
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                TextField("Search songs or artists", text: $query)
                    .textFieldStyle(.roundedBorder)
                    .accessibilityLabel("Search songs or artists")
                Button("Import MP3s…", action: pickFiles).disabled(!model.canEdit)
            }
            if grouped.isEmpty {
                Spacer()
                Text(query.isEmpty ? "Drop MP3s here or choose Import MP3s." : "No songs match your search.")
                    .foregroundStyle(.secondary)
                Spacer()
            } else {
                List {
                    ForEach(grouped, id: \.key) { group in
                        Section(group.key) {
                            ForEach(group.value) { song in songRow(song) }
                        }
                    }
                }
                .listStyle(.inset)
            }
            Text("Drop MP3 files from Finder to add them to the player.")
                .font(.caption)
                .foregroundStyle(.secondary)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        .background(targeted ? Color.accentColor.opacity(0.12) : Color.clear, in: RoundedRectangle(cornerRadius: 8))
        .dropDestination(for: URL.self) { urls, _ in
            let files = urls.filter { $0.isFileURL && $0.pathExtension.lowercased() == "mp3" }
            guard model.canEdit, !files.isEmpty else { return false }
            model.importFiles(files)
            return true
        } isTargeted: { targeted = $0 }
        .sheet(item: $namePrompt) { NameEditor($0) }
        .alert(deletePrompt?.title ?? "", isPresented: Binding(
            get: { deletePrompt != nil }, set: { if !$0 { deletePrompt = nil } }
        ), presenting: deletePrompt) { prompt in
            Button("Delete", role: .destructive, action: prompt.delete)
            Button("Cancel", role: .cancel) {}
        } message: { prompt in
            Text(prompt.message)
        }
    }

    private func pickFiles() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.mp3]
        panel.allowsMultipleSelection = true
        panel.canChooseDirectories = false
        if panel.runModal() == .OK { model.importFiles(panel.urls) }
    }

    private func songRow(_ song: CardSong) -> some View {
        HStack {
            Text(song.title).lineLimit(1)
            Spacer()
            Menu {
                Button("Rename…") {
                    namePrompt = NamePrompt(title: "Rename song", initial: song.title) { title in
                        model.edit("Rename song") { card in
                            try card.renameSong(song, to: title)
                            return ("Song renamed.", nil)
                        }
                    }
                }
                Button("Delete…", role: .destructive) {
                    deletePrompt = DeletePrompt(title: "Delete “\(song.title)”?",
                                                message: "This removes the song from the player and its playlists.") {
                        model.edit("Delete song") { card in
                            try card.deleteSong(song)
                            return ("Song deleted.", nil)
                        }
                    }
                }
            } label: {
                Image(systemName: "ellipsis.circle").accessibilityLabel("Actions for \(song.title)")
            }
            .menuStyle(.borderlessButton)
            .fixedSize()
            .disabled(!model.canEdit)
        }
    }
}

@MainActor
struct UpdatesPage: View {
    @ObservedObject var model: PlayerModel

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack {
                if let version = model.release?.version {
                    Text("Latest release: \(version.description)")
                } else if model.checkedUpdates {
                    Text("No updates available")
                }
                Spacer()
                Button("Check for Updates") { model.checkUpdates() }.disabled(model.busy != nil)
            }
            GroupBox {
                HStack {
                    VStack(alignment: .leading, spacing: 5) {
                        Text("Mac app").font(.headline)
                        Text("Installed version: \(ReleaseService.installedVersion?.description ?? "Unknown")")
                            .foregroundStyle(.secondary)
                    }
                    Spacer()
                    Button("Update Mac App") { model.updateApp() }
                        .disabled(!model.hasAppUpdate || model.busy != nil)
                }.padding(8)
            }
            GroupBox {
                HStack {
                    VStack(alignment: .leading, spacing: 5) {
                        Text("MP3 player").font(.headline)
                        Text(firmwareSummary).foregroundStyle(.secondary)
                        if let result = model.data?.info.update, result.hasPrefix("failed:") {
                            Text("The last update did not finish. \(String(result.dropFirst(7)))")
                                .foregroundStyle(.secondary)
                                .textSelection(.enabled)
                            Button("Copy details") { model.copyFirmwareDetails(result) }
                        }
                    }
                    Spacer()
                    Button("Copy Update to Player") { model.updateFirmware() }
                        .disabled(!model.hasFirmwareUpdate || !model.canEdit)
                }.padding(8)
            }
            Spacer()
        }
    }

    private var firmwareSummary: String {
        guard model.card != nil else { return "Plug in the player and choose Add > USB drive." }
        guard let version = model.data?.info.version else { return "Update needed." }
        return "Installed version: \(version.description)"
    }
}
