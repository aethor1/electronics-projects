import AppKit
import Combine
import PlayerCore
import SwiftUI
import UniformTypeIdentifiers

enum Page: String, CaseIterable, Identifiable {
    case playlists = "Playlists"
    case songs = "Songs"
    case youtube = "YouTube to MP3"
    case flashcards = "Flashcards"
    case player = "Player"
    case updates = "Updates"

    var id: Self { self }
    var needsPlayer: Bool { self != .youtube && self != .updates }
    var icon: String {
        switch self {
        case .playlists: return "music.note.list"
        case .songs: return "music.note"
        case .youtube: return "play.rectangle.fill"
        case .flashcards: return "rectangle.on.rectangle"
        case .player: return "ipod"
        case .updates: return "arrow.down.circle"
        }
    }
}

@MainActor
struct ContentView: View {
    @ObservedObject var model: PlayerModel
    @State var page: Page = .playlists
    @Environment(\.colorScheme) private var scheme
    @Environment(\.controlActiveState) private var activeState
    private let timer = Timer.publish(every: 2, on: .main, in: .common).autoconnect()

    var body: some View {
        VStack(spacing: 0) {
            if model.card == nil && page.needsPlayer {
                ConnectionGuide { page = .youtube }
            } else if model.data == nil && page.needsPlayer {
                VStack(spacing: 14) {
                    Label("Couldn’t read the player", systemImage: "externaldrive.badge.exclamationmark")
                        .font(.title2.bold())
                    HStack {
                        Button("Eject") { model.eject() }
                        Button("Try Again") { model.reload() }.buttonStyle(.borderedProminent)
                    }
                    .disabled(model.busy != nil)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                HStack(spacing: 0) {
                    sidebar
                    Divider()
                    VStack(alignment: .leading, spacing: 0) {
                        PageHeading(page: page)
                        currentPage
                            .padding(.horizontal, 26)
                            .padding(.vertical, 16)
                    }
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                }
            }
            if model.busy != nil || model.problem != nil || model.status != nil {
                Divider()
                feedback
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 20)
                    .padding(.vertical, 10)
            }
        }
        .tint(scheme == .dark ? Color(red: 0.76, green: 0.65, blue: 1) : .grape)
        .onAppear { model.refreshConnection() }
        .onReceive(timer) { _ in model.refreshConnection() }
        .onChange(of: model.card) { card in
            if card == nil && page.needsPlayer { page = .playlists }
        }
        .onChange(of: page) { newPage in
            if newPage == .updates && !model.checkedUpdates { model.checkUpdates() }
        }
    }

    private func navigationRow(_ item: Page) -> some View {
        HStack(spacing: 10) {
            Image(systemName: item.icon)
                .font(.system(size: 12, weight: .bold))
                .foregroundStyle(.white)
                .frame(width: 24, height: 24)
                .background(item.color, in: RoundedRectangle(cornerRadius: 7))
                .accessibilityHidden(true)
            Text(item.rawValue)
                .font(.system(size: 14, weight: item == page ? .bold : .medium, design: .rounded))
                .foregroundStyle(activeState == .inactive ? Color(nsColor: .labelColor) : .primary)
        }
        .padding(.horizontal, 4)
        .padding(.vertical, 5)
        .tag(item)
    }

    private var sidebar: some View {
        VStack(spacing: 0) {
            HStack(spacing: 9) {
                Equalizer()
                Text("MP3 Player").font(.system(size: 18, weight: .heavy, design: .rounded))
            }
            .padding(.top, 23)
            .padding(.bottom, 9)
            List(selection: Binding<Page?>(get: { page }, set: { if let value = $0 { page = value } })) {
                Section {
                    ForEach([Page.playlists, .songs, .youtube, .flashcards]) { item in
                        navigationRow(item)
                    }
                } header: {
                    Text("Library").foregroundStyle(Color(nsColor: .secondaryLabelColor))
                }
                Section {
                    ForEach([Page.player, .updates]) { item in
                        navigationRow(item)
                    }
                } header: {
                    Text("Device").foregroundStyle(Color(nsColor: .secondaryLabelColor))
                }
            }
            .listStyle(.sidebar)
            .padding(.top, 10)
            AppearancePicker()
                .pickerStyle(.segmented)
                .labelsHidden()
                .padding(12)
            Divider()
            VStack(alignment: .leading, spacing: 10) {
                HStack(spacing: 7) {
                    Circle().fill(model.card == nil ? Color.secondary : .lagoon).frame(width: 9, height: 9)
                    Text(model.card == nil ? "Not connected" : "Connected").font(.headline)
                }
                if let data = model.data {
                    Text("\(data.songs.count) of \(data.info.maxSongs) songs")
                        .font(.callout).foregroundStyle(.secondary)
                }
                if model.card == nil {
                    Button("How to Connect") { page = .playlists }
                } else {
                    HStack {
                        Button { model.eject() } label: {
                            Label("Eject", systemImage: "eject.fill").frame(maxWidth: .infinity)
                        }
                        .help("Eject before unplugging the player")
                        .keyboardShortcut("e", modifiers: .command)
                        Button { model.reload() } label: { Image(systemName: "arrow.clockwise") }
                            .help("Refresh player")
                            .accessibilityLabel("Refresh player")
                            .keyboardShortcut("r", modifiers: .command)
                    }
                    .disabled(model.busy != nil)
                }
            }
            .padding(16)
        }
        .frame(width: 202)
        .background(.regularMaterial)
    }

    @ViewBuilder private var currentPage: some View {
        switch page {
        case .playlists: PlaylistsPage(model: model)
        case .songs: SongsPage(model: model)
        case .youtube: YouTubePage(model: model, converter: model.converter)
        case .flashcards: FlashcardsPage(model: model)
        case .player:
            if let data = model.data {
                PlayerPage(model: model, data: data)
                    .id((model.card?.root.path ?? "") + "\n" + data.settings.text())
            }
        case .updates: UpdatesPage(model: model, converter: model.converter)
        }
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
        return Dictionary(grouping: results, by: \.artistLabel).sorted {
            $0.key.localizedStandardCompare($1.key) == .orderedAscending
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                TextField("Search songs or artists", text: $query)
                    .textFieldStyle(.roundedBorder)
                    .accessibilityLabel("Search songs or artists")
                Button(action: pickFiles) { Label("Import MP3s…", systemImage: "plus") }
                    .buttonStyle(PrimaryAction())
                    .keyboardShortcut("o", modifiers: .command)
                    .disabled(!model.canEdit)
            }
            if grouped.isEmpty {
                VStack(spacing: 10) {
                    Image(systemName: query.isEmpty ? "music.note" : "magnifyingglass").font(.largeTitle)
                    Text(query.isEmpty ? "Add your first song" : "No matching songs").font(.title2.bold())
                    if query.isEmpty {
                        Text("Drop MP3s here or click Import MP3s above.").foregroundStyle(.secondary)
                    } else {
                        Button("Clear Search") { query = "" }
                    }
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                List {
                    ForEach(grouped, id: \.key) { group in
                        Section(group.key) {
                            ForEach(group.value) { song in songRow(song) }
                        }
                    }
                }
                .listStyle(.inset)
                .clipShape(RoundedRectangle(cornerRadius: 12))
            }
            if !grouped.isEmpty {
                Text("You can also drag MP3 files here from Finder.")
                    .font(.caption).foregroundStyle(.secondary)
            }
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
    @ObservedObject var converter: YouTubeConverter

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            HStack {
                if let version = model.release?.version {
                    Text("Latest release: \(version.description)")
                } else if !model.checkedUpdates {
                    Text("Check GitHub for new versions.").foregroundStyle(.secondary)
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
                        if model.hasAppUpdate && converter.busy {
                            Text("Wait for the MP3 to finish before updating.").foregroundStyle(.secondary)
                        } else if model.hasAppUpdate && !model.deckDrafts.isEmpty {
                            Text("Save or discard your flashcard edits first.").foregroundStyle(.secondary)
                        }
                    }
                    Spacer()
                    Button("Update Mac App") { model.updateApp() }
                        .disabled(!model.hasAppUpdate || model.busy != nil || converter.busy || !model.deckDrafts.isEmpty)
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
        guard let version = model.data?.info.version else { return "Installed version unknown" }
        return "Installed version: \(version.description)"
    }
}
