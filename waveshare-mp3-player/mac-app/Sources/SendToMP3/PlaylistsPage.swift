import AppKit
import PlayerCore
import SwiftUI
import UniformTypeIdentifiers

@MainActor
struct PlaylistsPage: View {
    @ObservedObject var model: PlayerModel
    @State private var query = ""
    @State private var namePrompt: NamePrompt?
    @State private var deletePrompt: DeletePrompt?
    @State private var coverError: String?
    @State private var coverRevision = 0

    private var covers: PlaylistCovers? { model.card.map { PlaylistCovers(volume: $0.root) } }
    private var lists: [Playlist] { model.data?.playlists ?? [] }
    private var songs: [CardSong] { model.data?.songs ?? [] }
    private var selected: Playlist? { lists.first { $0.id == model.selectedPlaylist } }
    private var filteredSongs: [CardSong] {
        guard !query.isEmpty else { return songs }
        return songs.filter { $0.title.localizedCaseInsensitiveContains(query) || $0.artist.localizedCaseInsensitiveContains(query) }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if let selected {
                editorHeader(selected)
                HStack(alignment: .top, spacing: 16) {
                    trackList(selected)
                    library(selected)
                }
            } else if let data = model.data {
                gallery(data)
            }
        }
        .alert("Couldn’t save the cover", isPresented: Binding(
            get: { coverError != nil }, set: { if !$0 { coverError = nil } }
        )) {
            Button("OK", role: .cancel) {}
        } message: { Text(coverError ?? "") }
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

    private func gallery(_ data: CardSnapshot) -> some View {
        let presets = data.artistPresets
        let full = lists.count >= data.info.maxPlaylists
        let columns = [GridItem(.adaptive(minimum: 134, maximum: 190), spacing: 18, alignment: .top)]
        return VStack(alignment: .leading, spacing: 14) {
            HStack {
                Group {
                    if full {
                        Text("Playlist limit reached. Delete a playlist to make room.")
                    } else if lists.isEmpty {
                        Text(presets.isEmpty ? "Make your first playlist." : "Start from an artist or make your own mix.")
                    } else {
                        Text("\(lists.count) of \(data.info.maxPlaylists) playlists")
                    }
                }
                .foregroundStyle(.secondary)
                Spacer()
                Button(action: newPlaylist) { Label("New Playlist", systemImage: "plus") }
                    .buttonStyle(PrimaryAction())
                    .keyboardShortcut("n", modifiers: [.command, .shift])
                    .disabled(!model.canEdit || full)
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 16) {
                    if !lists.isEmpty {
                        Text("On your player").font(.system(.title2, design: .rounded).weight(.bold)).accessibilityAddTraits(.isHeader)
                        LazyVGrid(columns: columns, alignment: .leading, spacing: 18) {
                            ForEach(lists) { list in
                                Button {
                                    query = ""
                                    model.selectedPlaylist = list.id
                                } label: {
                                    tile(list.name, count: list.songs.count, file: covers?.file(list.id))
                                }
                                .buttonStyle(.plain)
                                .help("Open \(list.name)")
                                .disabled(!model.canEdit)
                            }
                        }
                    }
                    if !presets.isEmpty {
                        if !lists.isEmpty { Divider() }
                        VStack(alignment: .leading, spacing: 4) {
                            Text("Artist playlists").font(.system(.title2, design: .rounded).weight(.bold)).accessibilityAddTraits(.isHeader)
                            Text("Add all of one artist’s songs as an editable playlist.").foregroundStyle(.secondary)
                        }
                        LazyVGrid(columns: columns, alignment: .leading, spacing: 18) {
                            ForEach(presets) { preset in
                                Button {
                                    query = ""
                                    model.edit("Add artist playlist") { card in
                                        let id = try card.createArtistPlaylist(preset.artist)
                                        return ("Added \(preset.artist) to Playlists.", id)
                                    }
                                } label: {
                                    tile(preset.artist, count: preset.songs.count, add: true)
                                }
                                .buttonStyle(.plain)
                                .accessibilityLabel("Add \(preset.artist) playlist, \(songCount(preset.songs.count))")
                                .help("Create a playlist with all \(preset.artist) songs")
                                .disabled(!model.canEdit || full)
                            }
                        }
                    } else if lists.isEmpty {
                        Label("Import MP3s with artist names in Songs to see artist playlists.", systemImage: "music.note")
                            .foregroundStyle(.secondary).padding(.vertical, 24)
                    }
                    Button("Photo credits") {
                        NSWorkspace.shared.open(Artwork.folder.appendingPathComponent("Artists/Credits.txt"))
                    }
                    .buttonStyle(.link).font(.caption).padding(.top, 4)
                }
                .padding(.trailing, 10).padding(.vertical, 4)
                .frame(maxWidth: .infinity, alignment: .leading)
            }
        }
    }

    private func tile(_ name: String, count: Int, file: URL? = nil, add: Bool = false) -> some View {
        VStack(alignment: .leading, spacing: 7) {
            PlaylistArtwork(name: name, custom: file)
                .shadow(color: .midnight.opacity(0.12), radius: 4, y: 3)
            Text(name).font(.system(.headline, design: .rounded).weight(.bold)).lineLimit(1)
            HStack {
                Text(songCount(count)).foregroundStyle(.secondary)
                Spacer()
                if add {
                    Label("Add", systemImage: "plus")
                        .font(.system(.caption, design: .rounded).weight(.bold))
                        .padding(.horizontal, 9).padding(.vertical, 4)
                        .background(Color.grape.opacity(0.15), in: Capsule())
                }
            }
            .font(.callout)
        }
        .contentShape(Rectangle())
    }

    private func songCount(_ count: Int) -> String { count == 1 ? "1 song" : "\(count) songs" }

    private func editorHeader(_ list: Playlist) -> some View {
        let file = covers?.file(list.id)
        let hasCover = file.map { FileManager.default.fileExists(atPath: $0.path) } ?? false
        return HStack(spacing: 14) {
            Button {
                model.selectedPlaylist = nil
            } label: { Label("All Playlists", systemImage: "chevron.left") }
            .keyboardShortcut("[", modifiers: .command)
            Button { chooseCover(list) } label: {
                PlaylistArtwork(name: list.name, custom: file).frame(width: 72, height: 72).id(coverRevision)
            }
            .buttonStyle(.plain)
            .accessibilityLabel("Choose cover for \(list.name)")
            .help("Choose an image to use on this Mac")
            VStack(alignment: .leading, spacing: 6) {
                Text(list.name).font(.system(.title2, design: .rounded).weight(.bold)).lineLimit(1)
                HStack {
                    Button(hasCover ? "Change Cover…" : "Choose Cover…") { chooseCover(list) }
                    if hasCover {
                        Button("Reset Cover") { updateCover(list, image: nil) }
                    }
                }
                .buttonStyle(.link)
            }
            Spacer()
            playlistMenu(list).fixedSize()
        }
        .disabled(!model.canEdit)
    }

    private func chooseCover(_ list: Playlist) {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.image]
        panel.message = "Choose a playlist cover to show on this Mac."
        panel.prompt = "Use Cover"
        if panel.runModal() == .OK, let image = panel.url, selected?.id == list.id {
            updateCover(list, image: image)
        }
    }

    private func updateCover(_ list: Playlist, image: URL?) {
        guard model.canEdit, let covers else { return }
        do {
            if let image { try covers.save(image, for: list.id) }
            else { try covers.remove(list.id) }
            coverRevision += 1
        } catch {
            coverError = error.localizedDescription
        }
    }

    private func newPlaylist() {
        query = ""
        namePrompt = NamePrompt(title: "New playlist", initial: "") { name in
            model.edit("Create playlist") { card in
                let id = try card.createPlaylist(name)
                return ("Playlist created.", id)
            }
        }
    }

    private func playlistMenu(_ list: Playlist) -> some View {
        Menu("Playlist Actions") {
            Button("Rename…") {
                namePrompt = NamePrompt(title: "Rename playlist", initial: list.name) { name in
                    model.edit("Rename playlist") { card in
                        let id = try card.renamePlaylist(list, to: name)
                        do { try PlaylistCovers(volume: card.root).rename(list.id, to: id) }
                        catch { return ("Playlist renamed. Choose the cover again on this Mac.", id) }
                        return ("Playlist renamed.", id)
                    }
                }
            }
            Button("Delete…", role: .destructive) {
                deletePrompt = DeletePrompt(title: "Delete “\(list.name)”?",
                                            message: "The songs will stay in your library.") {
                    model.edit("Delete playlist") { card in
                        try card.deletePlaylist(list)
                        do { try PlaylistCovers(volume: card.root).remove(list.id) }
                        catch { return ("Playlist deleted. Its local cover couldn’t be removed.", nil) }
                        return ("Playlist deleted.", nil)
                    }
                }
            }
        }
        .disabled(!model.canEdit)
    }

    private func trackList(_ list: Playlist) -> some View {
        let labels = Dictionary(uniqueKeysWithValues: songs.map { ($0.path, $0) })
        return VStack(alignment: .leading, spacing: 8) {
            Text(songCount(list.songs.count)).font(.headline)
            Text(list.songs.isEmpty ? "Click + beside a song to add it." : "Drag songs to reorder them.")
                .foregroundStyle(.secondary).frame(height: 22)
            ScrollView {
                LazyVStack(spacing: 2) {
                    ForEach(list.songs.indices, id: \.self) { index in
                        trackRow(list, index: index, song: labels[list.songs[index]])
                    }
                }
                .padding(6)
            }
            .frame(maxHeight: .infinity)
            .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 8))
            HStack(spacing: 8) {
                dropLabel("Drop library songs here")
                    .dropDestination(for: String.self) { items, _ in
                        applyDrop(items, at: list.songs.count, to: list)
                    }
                dropLabel("Drop MP3 files here")
                    .dropDestination(for: URL.self) { files, _ in importIntoPlaylist(files, list: list) }
            }
        }
        .frame(maxWidth: .infinity)
    }

    private func dropLabel(_ label: String) -> some View {
        Text(label)
            .font(.caption)
            .frame(maxWidth: .infinity, minHeight: 36)
            .background(Color.grape.opacity(0.12), in: RoundedRectangle(cornerRadius: 10))
    }

    private func importIntoPlaylist(_ urls: [URL], list: Playlist) -> Bool {
        let files = urls.filter {
            $0.isFileURL && $0.pathExtension.lowercased() == "mp3" && !$0.lastPathComponent.hasPrefix("._")
        }
        guard model.canEdit, !files.isEmpty, let maxSongs = model.data?.info.maxSongs else { return false }
        model.edit("Import songs into playlist") { card in
            guard files.count <= maxSongs - list.songs.count else {
                throw PlayerError.limit("This playlist can hold up to \(maxSongs) songs.")
            }
            let imported = try card.importSongs(files)
            try card.savePlaylist(list, paths: list.songs + imported.map(\.path))
            return ("Songs copied and playlist saved.", list.id)
        }
        return true
    }

    private func trackRow(_ list: Playlist, index: Int, song: CardSong?) -> some View {
        let path = list.songs[index]
        return HStack(spacing: 8) {
            Image(systemName: "line.3.horizontal").foregroundStyle(.secondary)
            VStack(alignment: .leading, spacing: 2) {
                Text(song?.title ?? URL(fileURLWithPath: path).deletingPathExtension().lastPathComponent)
                    .lineLimit(1)
                Text(song?.artistLabel ?? "Song unavailable").font(.caption).foregroundStyle(.secondary).lineLimit(1)
            }
            Spacer()
            Menu {
                Button("Move Up") { _ = applyDrop(["track:\(index):\(list.id)"], at: index - 1, to: list) }
                    .disabled(index == 0)
                Button("Move Down") { _ = applyDrop(["track:\(index):\(list.id)"], at: index + 2, to: list) }
                    .disabled(index == list.songs.count - 1)
                Button("Remove from Playlist", role: .destructive) {
                    var paths = list.songs
                    paths.remove(at: index)
                    save(paths, to: list)
                }
            } label: {
                Image(systemName: "ellipsis.circle").accessibilityLabel("Playlist song actions")
            }
            .menuStyle(.borderlessButton)
            .fixedSize()
            .disabled(!model.canEdit)
        }
        .padding(6)
        .contentShape(Rectangle())
        .draggable("track:\(index):\(list.id)")
        .dropDestination(for: String.self) { items, _ in applyDrop(items, at: index, to: list) }
    }

    private func library(_ list: Playlist) -> some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Song Library").font(.headline)
            TextField("Search the library", text: $query).textFieldStyle(.roundedBorder)
            ScrollView {
                LazyVStack(spacing: 2) {
                    if filteredSongs.isEmpty {
                        Text(query.isEmpty ? "Drop MP3s on the left to get started." : "No matching songs.")
                            .foregroundStyle(.secondary).padding()
                    }
                    ForEach(filteredSongs) { song in
                        HStack {
                            VStack(alignment: .leading, spacing: 2) {
                                Text(song.title).lineLimit(1)
                                Text(song.artistLabel).font(.caption).foregroundStyle(.secondary).lineLimit(1)
                            }
                            Spacer()
                            Button {
                                save(list.songs + [song.path], to: list)
                            } label: { Image(systemName: "plus.circle") }
                            .buttonStyle(.borderless)
                            .accessibilityLabel("Add \(song.title) to playlist")
                            .disabled(!model.canEdit)
                        }
                        .padding(6)
                        .contentShape(Rectangle())
                        .draggable("song:" + song.path)
                    }
                }
                .padding(6)
            }
            .frame(maxHeight: .infinity)
            .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 8))
        }
        .frame(maxWidth: .infinity)
    }

    private func applyDrop(_ items: [String], at index: Int, to list: Playlist) -> Bool {
        guard model.canEdit, (0...list.songs.count).contains(index) else { return false }
        var paths = list.songs
        if items.count == 1, let item = items.first, item.hasPrefix("track:") {
            let parts = item.split(separator: ":", maxSplits: 2)
            guard parts.count == 3, parts[2] == list.id,
                  let source = Int(parts[1]), paths.indices.contains(source) else { return false }
            let song = paths.remove(at: source)
            paths.insert(song, at: index > source ? index - 1 : index)
        } else {
            let allowed = Set(songs.map(\.path))
            let added = items.compactMap { item -> String? in
                let path = String(item.dropFirst(5))
                return item.hasPrefix("song:") && allowed.contains(path) ? path : nil
            }
            guard !added.isEmpty else { return false }
            paths.insert(contentsOf: added, at: index)
        }
        if paths != list.songs { save(paths, to: list) }
        return true
    }

    private func save(_ paths: [String], to list: Playlist) {
        model.edit("Save playlist") { card in
            try card.savePlaylist(list, paths: paths)
            return ("Playlist saved.", list.id)
        }
    }
}
