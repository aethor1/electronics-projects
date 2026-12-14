import AppKit
import PlayerCore
import SwiftUI

@MainActor
struct PlaylistsPage: View {
    @ObservedObject var model: PlayerModel
    @State private var query = ""
    @State private var namePrompt: NamePrompt?
    @State private var deletePrompt: DeletePrompt?

    private var lists: [Playlist] { model.data?.playlists ?? [] }
    private var songs: [CardSong] { model.data?.songs ?? [] }
    private var selected: Playlist? { lists.first { $0.id == model.selectedPlaylist } }
    private var filteredSongs: [CardSong] {
        guard !query.isEmpty else { return songs }
        return songs.filter { $0.title.localizedCaseInsensitiveContains(query) || $0.artist.localizedCaseInsensitiveContains(query) }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            HStack {
                Picker("Playlist", selection: $model.selectedPlaylist) {
                    if lists.isEmpty { Text("No playlists yet").tag(String?.none) }
                    ForEach(lists) { list in Text(list.name).tag(Optional(list.id)) }
                }
                .frame(maxWidth: 320)
                Button("New Playlist…", action: newPlaylist).disabled(!model.canEdit)
                Spacer()
                if let selected { playlistMenu(selected) }
            }
            if let selected {
                HStack(alignment: .top, spacing: 16) {
                    trackList(selected)
                    library(selected)
                }
            } else {
                VStack(alignment: .leading, spacing: 8) {
                    Text("Make a playlist").font(.title2.weight(.semibold))
                    Text("Choose New Playlist, then add songs from your library.").foregroundStyle(.secondary)
                }
                .frame(maxHeight: .infinity, alignment: .center)
            }
        }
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

    private func newPlaylist() {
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
                        return ("Playlist renamed.", id)
                    }
                }
            }
            Button("Delete…", role: .destructive) {
                deletePrompt = DeletePrompt(title: "Delete “\(list.name)”?",
                                            message: "The songs will stay in your library.") {
                    model.edit("Delete playlist") { card in
                        try card.deletePlaylist(list)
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
            Text(list.name).font(.headline).lineLimit(1)
            Text("\(list.songs.count) songs · Drag to reorder").font(.caption).foregroundStyle(.secondary)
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
            .background(Color.accentColor.opacity(0.10), in: RoundedRectangle(cornerRadius: 6))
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
                Text(song?.artist ?? "Song unavailable").font(.caption).foregroundStyle(.secondary).lineLimit(1)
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
                    ForEach(filteredSongs) { song in
                        HStack {
                            VStack(alignment: .leading, spacing: 2) {
                                Text(song.title).lineLimit(1)
                                Text(song.artist).font(.caption).foregroundStyle(.secondary).lineLimit(1)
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
