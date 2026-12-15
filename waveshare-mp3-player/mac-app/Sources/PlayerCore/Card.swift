import Foundation
import Darwin

public enum FATName {
    private static let forbidden = CharacterSet(charactersIn: "\\/:*?\"<>|").union(.controlCharacters)

    public static func part(_ input: String, fallback: String, suffix: String = "", maxBytes: Int = 240) -> String {
        var result = input.precomposedStringWithCanonicalMapping
        result = result.components(separatedBy: forbidden).joined(separator: "-")
        result = trim(result)
        if result.isEmpty { result = fallback }
        let reserved = ["CON", "PRN", "AUX", "NUL"]
            + (1...9).flatMap { ["COM\($0)", "LPT\($0)"] }
        if reserved.contains(String(result.prefix { $0 != "." }).uppercased()) { result = "_" + result }
        while !result.isEmpty &&
                (result.utf16.count + suffix.utf16.count > 100 || result.utf8.count + suffix.utf8.count > maxBytes) {
            result.removeLast()
        }
        result = trim(result)
        return (result.isEmpty ? "_" : result) + suffix
    }

    private static func trim(_ value: String) -> String {
        value.trimmingCharacters(in: .whitespacesAndNewlines.union(CharacterSet(charactersIn: ".")))
    }

    static func key(_ name: String) -> String {
        name.precomposedStringWithCanonicalMapping.folding(options: [.caseInsensitive], locale: Locale(identifier: "en_US_POSIX"))
    }
}

public struct CardSong: Identifiable, Hashable, Sendable {
    public let artist: String
    public let filename: String
    public var title: String { String(filename.dropLast(4)) }
    public var path: String { artist.isEmpty ? "/Music/\(filename)" : "/Music/\(artist)/\(filename)" }
    public var artistLabel: String { artist.isEmpty ? "Other songs" : artist }
    public var id: String { path }

    public init(artist: String, filename: String) {
        self.artist = artist.precomposedStringWithCanonicalMapping
        self.filename = filename.precomposedStringWithCanonicalMapping
    }
}

public struct Playlist: Identifiable, Equatable, Sendable {
    public let filename: String
    public let songs: [String]
    public var name: String { String(filename.dropLast(5)) }
    public var id: String { filename }

    static func filename(for name: String) -> String {
        FATName.part(name, fallback: "Playlist", suffix: ".m3u8")
    }

    public static func paths(in text: String) -> [String] {
        text.split(whereSeparator: \.isNewline).compactMap {
            let line = $0.drop(while: { $0 == "\u{FEFF}" })
            let parts = line.split(separator: "/", omittingEmptySubsequences: false)
            guard (3...4).contains(parts.count), parts[0].isEmpty, parts[1] == "Music",
                  parts.dropFirst(2).allSatisfy({ !$0.isEmpty && !$0.hasPrefix(".") }),
                  line.lowercased().hasSuffix(".mp3") else { return nil }
            return String(line)
        }
    }
}

public struct ArtistPreset: Identifiable, Equatable, Sendable {
    public let artist: String
    public let songs: [String]
    public var id: String { FATName.key(artist) }
}

public struct CardSnapshot: Sendable {
    public let info: PlayerInfo
    public let settings: Settings
    public let songs: [CardSong]
    public let playlists: [Playlist]
    public let flashcardDecks: [FlashcardDeck]?

    public var artistPresets: [ArtistPreset] {
        let existing = Set(playlists.map { FATName.key($0.filename) })
        let groups = Dictionary(grouping: songs) { FATName.key($0.artist) }
        return groups.compactMap { key, tracks -> ArtistPreset? in
            guard let artist = tracks.first?.artist, !key.isEmpty, key != FATName.key("Unknown Artist"),
                  !existing.contains(FATName.key(Playlist.filename(for: artist))) else { return nil }
            return ArtistPreset(artist: artist, songs: tracks.map(\.path))
        }.sorted { $0.artist.localizedStandardCompare($1.artist) == .orderedAscending }
    }
}

public struct PlayerCard: Equatable, Sendable {
    public static let marker = ".addys-mp3-player"
    public let root: URL
    private let device: dev_t
    private let inode: ino_t
    private var fm: FileManager { .default }

    public init(root: URL) throws {
        self.root = root
        var info = stat()
        guard lstat(root.path, &info) == 0 else { throw PlayerError.disconnected }
        device = info.st_dev
        inode = info.st_ino
        try check()
    }

    public func check() throws {
        var info = stat()
        guard lstat(root.path, &info) == 0, info.st_dev == device, info.st_ino == inode,
              (info.st_mode & mode_t(S_IFMT)) == mode_t(S_IFDIR),
              fm.fileExists(atPath: root.appendingPathComponent(Self.marker).path) else {
            throw PlayerError.disconnected
        }
    }

    private func directory(_ parent: URL, _ name: String, create: Bool = false) throws -> URL {
        try check()
        let url = parent.appendingPathComponent(name, isDirectory: true)
        if let type = try itemType(url) {
            guard type == mode_t(S_IFDIR) else { throw PlayerError.invalid("The player has an unreadable folder named \(name).") }
        } else if create {
            try fm.createDirectory(at: url, withIntermediateDirectories: false)
            try syncDirectory(parent)
        }
        return url
    }

    private func itemType(_ url: URL) throws -> mode_t? {
        var item = stat()
        if lstat(url.path, &item) == 0 { return item.st_mode & mode_t(S_IFMT) }
        if errno == ENOENT { return nil }
        throw posixError()
    }

    private func entries(_ folder: URL, includeHidden: Bool = false) throws -> [URL] {
        guard try itemType(folder) != nil else { return [] }
        return try fm.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil,
                                          options: includeHidden ? [] : [.skipsHiddenFiles])
            .sorted { $0.lastPathComponent.localizedStandardCompare($1.lastPathComponent) == .orderedAscending }
    }

    private func text(_ folder: URL, _ name: String) throws -> String {
        let item = folder.appendingPathComponent(name)
        guard let type = try itemType(item) else { return "" }
        guard type == mode_t(S_IFREG) else { throw PlayerError.invalid("The player has an unreadable file named \(name).") }
        return try String(contentsOf: item, encoding: .utf8)
    }

    public func snapshot() throws -> CardSnapshot {
        let player = try directory(root, "Player")
        let info = try PlayerInfo(text(player, "info.txt"))
        let settings = try Settings(text(player, "settings.txt"))
        let result = try CardSnapshot(info: info, settings: settings, songs: songs(), playlists: playlists(),
                                      flashcardDecks: try? flashcardDecks())
        try check()
        return result
    }

    private func songs() throws -> [CardSong] {
        let music = try directory(root, "Music")
        var result: [CardSong] = []
        for artist in try entries(music) {
            guard try itemType(artist) == mode_t(S_IFDIR) else {
                if artist.pathExtension.lowercased() == "mp3" {
                    result.append(CardSong(artist: "", filename: artist.lastPathComponent))
                }
                continue
            }
            for file in try entries(artist) where file.pathExtension.lowercased() == "mp3" {
                if try itemType(file) == mode_t(S_IFREG) {
                    result.append(CardSong(artist: artist.lastPathComponent, filename: file.lastPathComponent))
                }
            }
        }
        return result
    }

    private func playlists() throws -> [Playlist] {
        let folder = try directory(root, "Playlists")
        return try entries(folder).filter { $0.pathExtension.lowercased() == "m3u8" }.map {
            Playlist(filename: $0.lastPathComponent, songs: try Playlist.paths(in: text(folder, $0.lastPathComponent)))
        }
    }

    public func importSongs(_ files: [URL]) throws -> [CardSong] {
        let valid = files.filter { $0.pathExtension.lowercased() == "mp3" && !$0.lastPathComponent.hasPrefix("._") }
        guard !valid.isEmpty else { throw PlayerError.invalid("Choose one or more MP3 files.") }
        let state = try snapshot()
        guard valid.count <= state.info.maxSongs - state.songs.count else {
            throw PlayerError.limit("The player has room for \(max(0, state.info.maxSongs - state.songs.count)) more songs.")
        }
        let music = try directory(root, "Music", create: true)
        var imported: [CardSong] = []
        for file in valid {
            guard try itemType(file) == mode_t(S_IFREG) else { throw PlayerError.invalid("Choose MP3 files from Finder.") }
            let tags = try SongMetadata(file: file)
            let name = FATName.part(tags.artist, fallback: "Unknown Artist", maxBytes: 112)
            let existing = try entries(music, includeHidden: true).first { FATName.key($0.lastPathComponent) == FATName.key(name) }
            let artist = try directory(music, existing?.lastPathComponent ?? name, create: true)
            let byteLimit = 240 - "/Music//".utf8.count - artist.lastPathComponent.utf8.count
            guard byteLimit > 16 else { throw PlayerError.invalid("This artist folder has a name that is too long.") }
            let names = Set(try entries(artist, includeHidden: true).map { FATName.key($0.lastPathComponent) })
            var filename = FATName.part(tags.title, fallback: "Untitled", suffix: ".mp3", maxBytes: byteLimit)
            var number = 2
            while names.contains(FATName.key(filename)) {
                filename = FATName.part(tags.title, fallback: "Untitled", suffix: " (\(number)).mp3", maxBytes: byteLimit)
                number += 1
            }
            try copy(file, to: artist.appendingPathComponent(filename), replacing: false)
            imported.append(CardSong(artist: artist.lastPathComponent, filename: filename))
        }
        return imported
    }

    private func songFolder(_ song: CardSong) throws -> URL {
        let music = try directory(root, "Music")
        return try song.artist.isEmpty ? music : directory(music, song.artist)
    }

    public func renameSong(_ song: CardSong, to title: String) throws {
        let folder = try songFolder(song)
        let source = folder.appendingPathComponent(song.filename)
        let limit = 240 - "/Music//".utf8.count - song.artist.utf8.count
        guard limit > 5 else { throw PlayerError.invalid("This artist folder has a name that is too long.") }
        let filename = FATName.part(title, fallback: "Untitled", suffix: ".mp3", maxBytes: limit)
        guard filename != song.filename else { return }
        let destination = folder.appendingPathComponent(filename)
        let replacement = CardSong(artist: song.artist, filename: filename)
        try ensureAvailable(destination, except: song.filename)
        if FATName.key(filename) == FATName.key(song.filename) {
            try changeReferences(to: song, replacement: replacement) {
                try rename(source, to: destination)
            }
        } else {
            try copy(source, to: destination, replacing: false)
            try changeReferences(to: song, replacement: replacement) { try remove(source) }
        }
    }

    public func deleteSong(_ song: CardSong) throws {
        let source = try songFolder(song).appendingPathComponent(song.filename)
        try changeReferences(to: song, replacement: nil) { try remove(source) }
    }

    private func changeReferences(to song: CardSong, replacement: CardSong?, finish: () throws -> Void) throws {
        let folder = try directory(root, "Playlists")
        var changed: [(URL, Data)] = []
        do {
            for list in try playlists() {
                let paths = list.songs.compactMap { FATName.key($0) == FATName.key(song.path) ? replacement?.path : $0 }
                guard paths != list.songs else { continue }
                let url = folder.appendingPathComponent(list.filename)
                changed.append((url, try Data(contentsOf: url)))
                try writePlaylist(paths, to: url)
            }
            try finish()
        } catch {
            let source = root.appendingPathComponent(String(song.path.dropFirst()))
            if (try? itemType(source)) == mode_t(S_IFREG) {
                for (url, data) in changed.reversed() { try? write(data, to: url) }
            }
            throw error
        }
    }

    public func createPlaylist(_ name: String) throws -> String {
        try createPlaylist(name, paths: [], state: snapshot())
    }

    public func createArtistPlaylist(_ artist: String) throws -> String {
        let state = try snapshot()
        let key = FATName.key(artist)
        guard let preset = state.artistPresets.first(where: { $0.id == key }) else {
            throw PlayerError.invalid("That playlist already exists or the artist has no songs on the player.")
        }
        return try createPlaylist(preset.artist, paths: preset.songs, state: state)
    }

    private func createPlaylist(_ name: String, paths: [String], state: CardSnapshot) throws -> String {
        guard state.playlists.count < state.info.maxPlaylists else {
            throw PlayerError.limit("The player can hold up to \(state.info.maxPlaylists) playlists.")
        }
        let folder = try directory(root, "Playlists", create: true)
        let filename = Playlist.filename(for: name)
        try writePlaylist(paths, to: folder.appendingPathComponent(filename), maxSongs: state.info.maxSongs, replacing: false)
        return filename
    }

    public func renamePlaylist(_ list: Playlist, to name: String) throws -> String {
        let folder = try directory(root, "Playlists")
        let filename = Playlist.filename(for: name)
        if filename != list.filename {
            let destination = folder.appendingPathComponent(filename)
            try ensureAvailable(destination, except: list.filename)
            try rename(folder.appendingPathComponent(list.filename), to: destination)
        }
        return filename
    }

    public func deletePlaylist(_ list: Playlist) throws {
        try remove(try directory(root, "Playlists").appendingPathComponent(list.filename))
    }

    public func savePlaylist(_ list: Playlist, paths: [String]) throws {
        let info = try PlayerInfo(text(directory(root, "Player"), "info.txt"))
        try writePlaylist(paths, to: directory(root, "Playlists").appendingPathComponent(list.filename), maxSongs: info.maxSongs)
    }

    private func writePlaylist(_ paths: [String], to url: URL, maxSongs: Int = .max, replacing: Bool = true) throws {
        guard paths.count <= maxSongs else {
            throw PlayerError.limit("This playlist can hold up to \(maxSongs) songs.")
        }
        let text = paths.isEmpty ? "" : paths.map(\.precomposedStringWithCanonicalMapping).joined(separator: "\n") + "\n"
        guard Playlist.paths(in: text) == paths else {
            throw PlayerError.invalid("This playlist contains a song with an invalid file path.")
        }
        try write(Data(text.utf8), to: url, replacing: replacing)
    }

    public func saveSettings(_ settings: Settings) throws {
        let data = Data(settings.text().utf8)
        guard data.count < 2000 else { throw PlayerError.limit("These player settings are too large to save.") }
        try write(data, to: directory(root, "Player", create: true).appendingPathComponent("settings.txt"))
    }

    public func stageFirmware(_ bytes: Data, manifest: FirmwareManifest) throws {
        try manifest.verify(bytes)
        let folder = try directory(root, "Player", create: true)
        let request = folder.appendingPathComponent("update.txt")
        if try itemType(request) != nil {
            throw PlayerError.exists("An update is already on the player. Eject it to install the update.")
        }
        try write(bytes, to: folder.appendingPathComponent("update.bin"))
        try write(Data(manifest.text.utf8), to: request, replacing: false)
    }

    private func ensureAvailable(_ target: URL, except: String? = nil) throws {
        let names = try entries(target.deletingLastPathComponent(), includeHidden: true).map(\.lastPathComponent)
        guard !names.contains(where: { $0 != except && FATName.key($0) == FATName.key(target.lastPathComponent) }) else {
            throw PlayerError.exists("That name is already in use. Choose another name.")
        }
    }

    private func copy(_ source: URL, to target: URL, replacing: Bool) throws {
        let input = try FileHandle(forReadingFrom: source)
        defer { try? input.close() }
        try commit(to: target, replacing: replacing) { output in
            while let chunk = try input.read(upToCount: 256 * 1024), !chunk.isEmpty {
                try self.check()
                try output.write(contentsOf: chunk)
            }
        }
    }

    private func write(_ bytes: Data, to target: URL, replacing: Bool = true) throws {
        try commit(to: target, replacing: replacing) { try $0.write(contentsOf: bytes) }
    }

    private func commit(to target: URL, replacing: Bool, fill: (FileHandle) throws -> Void) throws {
        try check()
        let folder = target.deletingLastPathComponent()
        let temp = folder.appendingPathComponent(".partial-\(UUID().uuidString)")
        let fd = open(temp.path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0o644)
        guard fd >= 0 else { throw posixError() }
        let output = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
        defer {
            try? output.close()
            if (try? check()) != nil { _ = unlink(temp.path) }
        }
        try fill(output)
        try syncFile(fd)
        if !replacing { try ensureAvailable(target) }
        try rename(temp, to: target)
        try syncFile(fd)
        try output.close()
        try check()
    }

    private func rename(_ source: URL, to target: URL) throws {
        try move(source, to: target)
        try syncDirectory(target.deletingLastPathComponent())
        try check()
    }

    private func move(_ source: URL, to target: URL) throws {
        try check()
        guard Darwin.rename(source.path, target.path) == 0 else { throw posixError() }
    }

    private func remove(_ url: URL) throws {
        try check()
        guard unlink(url.path) == 0 else { throw posixError() }
        try syncDirectory(url.deletingLastPathComponent())
        try check()
    }

    private func syncFile(_ fd: Int32) throws {
        if fcntl(fd, F_FULLFSYNC) == 0 { return }
        guard [EINVAL, ENOTSUP, ENOTTY, ENOSYS].contains(errno), fsync(fd) == 0 else { throw posixError() }
    }

    private func syncDirectory(_ folder: URL) throws {
        let fd = open(folder.path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW)
        guard fd >= 0 else { throw posixError() }
        defer { close(fd) }
        guard fsync(fd) == 0 || [EINVAL, ENOTSUP].contains(errno) else { throw posixError() }
    }

    private func posixError() -> Error { NSError(domain: NSPOSIXErrorDomain, code: Int(errno)) }
}

extension PlayerCard {
    private func deckDirectory(create: Bool = false) throws -> URL {
        try directory(directory(root, "Player", create: create), "cards", create: create)
    }

    private func deckFilename(_ name: String) -> String {
        FATName.part(name, fallback: "Deck", suffix: ".txt", maxBytes: 240 - "/Player/cards/progress/".utf8.count)
    }

    private func deckFiles(in folder: URL) throws -> [URL] {
        try entries(folder).filter { file in
            guard file.pathExtension.lowercased() == "txt" else { return false }
            return try itemType(file) == mode_t(S_IFREG)
        }
    }

    public func flashcardDecks() throws -> [FlashcardDeck] {
        let folder = try deckDirectory()
        let decks = try deckFiles(in: folder).map { file in
            let cards = try? FlashcardCodec.decode(Data(contentsOf: file, options: .mappedIfSafe))
            return FlashcardDeck(filename: file.lastPathComponent, cards: cards)
        }
        try check()
        return decks
    }

    public func createDeck(_ name: String, cards: [Flashcard] = []) throws -> String {
        let data = try FlashcardCodec.encode(cards)
        let folder = try deckDirectory()
        guard try deckFiles(in: folder).count < FlashcardCodec.maxDecks else {
            throw PlayerError.limit("The player can hold up to \(FlashcardCodec.maxDecks) decks.")
        }
        let filename = deckFilename(name)
        let target = try deckDirectory(create: true).appendingPathComponent(filename)
        try write(data, to: target, replacing: false)
        return filename
    }

    public func saveDeck(_ deck: FlashcardDeck, cards: [Flashcard]) throws {
        let data = try FlashcardCodec.encode(cards)
        let source = try existingDeck(deck, in: deckDirectory())
        try write(data, to: source)
    }

    public func renameDeck(_ deck: FlashcardDeck, to name: String) throws -> String {
        let folder = try deckDirectory()
        let source = try existingDeck(deck, in: folder)
        let filename = deckFilename(name)
        guard filename != deck.filename else { return filename }
        let target = folder.appendingPathComponent(filename)
        try ensureAvailable(target, except: source.lastPathComponent)

        let progress = try directory(folder, "progress")
        let oldProgress = try progressFile(for: deck, in: progress)
        let newProgress = progress.appendingPathComponent(filename)
        try ensureAvailable(newProgress, except: oldProgress?.lastPathComponent)
        if let oldProgress { try moveDeckFile(oldProgress, to: newProgress) }
        do {
            try moveDeckFile(source, to: target)
        } catch {
            if let oldProgress {
                try moveDeckFile(newProgress, to: oldProgress)
                try syncDirectory(progress)
            }
            throw error
        }
        if oldProgress != nil { try syncDirectory(progress) }
        try syncDirectory(folder)
        try check()
        return filename
    }

    public func deleteDeck(_ deck: FlashcardDeck) throws {
        let folder = try deckDirectory()
        let source = try existingDeck(deck, in: folder)
        let progress = try directory(folder, "progress")
        guard let oldProgress = try progressFile(for: deck, in: progress) else {
            try remove(source)
            return
        }
        let staged = progress.appendingPathComponent(".partial-\(UUID().uuidString)")
        try move(oldProgress, to: staged)
        do {
            try check()
            guard unlink(source.path) == 0 else { throw posixError() }
        } catch {
            try rename(staged, to: oldProgress)
            throw error
        }
        try syncDirectory(folder)
        try remove(staged)
        try check()
    }

    private func existingDeck(_ deck: FlashcardDeck, in folder: URL) throws -> URL {
        guard let file = try deckFiles(in: folder).first(where: { $0.lastPathComponent == deck.filename }) else {
            throw PlayerError.invalid("This deck is no longer on the player.")
        }
        return file
    }

    private func moveDeckFile(_ source: URL, to target: URL) throws {
        let oldName = source.lastPathComponent
        let newName = target.lastPathComponent
        guard oldName != newName else { return }
        guard FATName.key(oldName) == FATName.key(newName) else {
            try move(source, to: target)
            return
        }
        let staged = source.deletingLastPathComponent().appendingPathComponent(".partial-\(UUID().uuidString)")
        try move(source, to: staged)
        do {
            try move(staged, to: target)
        } catch {
            try rename(staged, to: source)
            throw error
        }
    }

    private func progressFile(for deck: FlashcardDeck, in folder: URL) throws -> URL? {
        let matches = try entries(folder, includeHidden: true).filter {
            FATName.key($0.lastPathComponent) == FATName.key(deck.filename)
        }
        guard let file = matches.first else { return nil }
        guard matches.count == 1, try itemType(file) == mode_t(S_IFREG) else {
            throw PlayerError.invalid("The progress file for this deck could not be read.")
        }
        return file
    }
}
