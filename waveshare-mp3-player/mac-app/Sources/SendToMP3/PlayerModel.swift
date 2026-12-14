import AppKit
import Combine
import Foundation
import PlayerCore

@MainActor
final class PlayerModel: ObservableObject {
    struct Problem {
        let message: String
        let details: String
    }

    let converter = YouTubeConverter()
    @Published private(set) var card: PlayerCard?
    @Published private(set) var data: CardSnapshot?
    @Published private(set) var busy: String?
    @Published private(set) var status: String?
    @Published private(set) var problem: Problem?
    @Published private(set) var release: MP3Release?
    @Published private(set) var checkedUpdates = false
    @Published var selectedPlaylist: String?
    @Published var selectedDeck: String?
    @Published var deckDrafts: [String: [Flashcard]] = [:]
    private var updateCopied = false
    private let preview: Bool

    init(previewCard: PlayerCard? = nil, previewDisconnected: Bool = false) {
        preview = previewCard != nil || previewDisconnected
        if let previewCard {
            card = previewCard
            data = try? previewCard.snapshot()
            selectedDeck = data?.flashcardDecks?.first?.id
        }
    }

    var canEdit: Bool { card != nil && data != nil && busy == nil }
    var hasAppUpdate: Bool {
        Updates.hasAppUpdate(latest: release?.version, installed: ReleaseService.installedVersion)
    }
    var hasFirmwareUpdate: Bool {
        Updates.hasPlayerUpdate(latest: release?.version, installed: data?.info.version)
    }

    func refreshConnection() {
        guard !preview, busy == nil else { return }
        if let card, (try? card.check()) != nil, data != nil { return }
        let volumes = FileManager.default.mountedVolumeURLs(includingResourceValuesForKeys: nil, options: []) ?? []
        let found = volumes.lazy.compactMap { try? PlayerCard(root: $0) }.first
        guard found != card || (found != nil && data == nil && problem == nil) else { return }
        setCard(found)
    }

    func reload() {
        guard busy == nil, let card else { return }
        setCard(card)
    }

    private func setCard(_ found: PlayerCard?) {
        if card != found {
            updateCopied = false
            selectedPlaylist = nil
            selectedDeck = nil
            deckDrafts = [:]
        }
        problem = nil
        status = nil
        card = found
        data = nil
        guard let found else { return }
        do {
            data = try found.snapshot()
            repairSelection()
        } catch {
            report("Read player", error)
        }
    }

    private func repairSelection() {
        if data?.playlists.contains(where: { $0.id == selectedPlaylist }) != true {
            selectedPlaylist = nil
        }
        if let decks = data?.flashcardDecks {
            if !decks.contains(where: { $0.id == selectedDeck }) { selectedDeck = decks.first?.id }
            deckDrafts = deckDrafts.filter { draft in
                guard let cards = decks.first(where: { $0.id == draft.key })?.cards else { return false }
                return cards != draft.value
            }
        }
    }

    func eject() {
        guard let card, busy == nil, !preview else { return }
        guard deckDrafts.isEmpty else {
            return report("Eject player", PlayerError.invalid("Save or discard your changes in Flashcards before ejecting."))
        }
        problem = nil
        do {
            try NSWorkspace.shared.unmountAndEjectDevice(at: card.root)
            let updating = updateCopied
            setCard(nil)
            status = updating
                ? "Keep the player plugged in until the update finishes and it restarts."
                : "You can unplug the player now."
        } catch {
            report("Eject player", error, fallback: "The Mac could not eject the player. Close any Finder windows using it and try again.")
        }
    }

    func importFiles(_ urls: [URL]) {
        edit("Copy songs") { card in
            let count = try card.importSongs(urls).count
            return ("Copied \(count) \(count == 1 ? "song" : "songs").", nil)
        }
    }

    func edit(_ label: String, selectingDeck: Bool = false,
              _ work: @escaping @Sendable (PlayerCard) throws -> (String, String?)) {
        guard canEdit, let card, !preview else { return }
        begin(label)
        Task {
            defer { busy = nil }
            do {
                let (message, selection) = try await Task.detached(priority: .userInitiated) {
                    try work(card)
                }.value
                data = try card.snapshot()
                if let selection {
                    if selectingDeck { selectedDeck = selection } else { selectedPlaylist = selection }
                }
                repairSelection()
                status = message
            } catch {
                if (try? card.check()) == nil {
                    setCard(nil)
                    report(label, error, fallback: PlayerError.disconnected.localizedDescription)
                } else {
                    data = try? card.snapshot()
                    repairSelection()
                    report(label, error)
                }
            }
        }
    }

    func checkUpdates() {
        guard busy == nil, !preview else { return }
        begin("Check for updates")
        release = nil
        checkedUpdates = false
        Task {
            defer { busy = nil }
            do {
                release = try await ReleaseService.latest()
                checkedUpdates = true
                status = Updates.summary(latest: release?.version, app: ReleaseService.installedVersion, player: data?.info)
            } catch {
                report("Check for updates", error, fallback: Updates.checkFailure(error))
            }
        }
    }

    func updateFirmware() {
        guard canEdit, let card, let release, hasFirmwareUpdate, !preview else { return }
        begin("Copy player update")
        Task {
            defer { busy = nil }
            do {
                let (bytes, manifest) = try await ReleaseService.firmware(release)
                try await Task.detached(priority: .userInitiated) {
                    try card.stageFirmware(bytes, manifest: manifest)
                }.value
                updateCopied = true
                status = "Update copied. Eject the player to install it, and keep it plugged in until it restarts."
            } catch {
                if (try? card.check()) == nil { setCard(nil) }
                if self.card == nil {
                    report("Copy player update", error, fallback: PlayerError.disconnected.localizedDescription)
                } else {
                    report("Copy player update", error, fallback: error is PlayerError ? nil :
                           "Could not copy the update. Check your internet connection and leave the player plugged in.")
                }
            }
        }
    }

    func updateApp() {
        guard busy == nil, !converter.busy, let release, hasAppUpdate, !preview, let id = Bundle.main.bundleIdentifier else { return }
        let unsaved = PlayerError.invalid("Save or discard your flashcard changes, then update the app.")
        guard deckDrafts.isEmpty else { return report("Install Mac app update", unsaved) }
        begin("Install Mac app update")
        let installed = Bundle.main.bundleURL
        Task {
            defer { busy = nil }
            do {
                let candidate = try await ReleaseService.prepareApp(release, installed: installed, bundleID: id)
                let staging = candidate.deletingLastPathComponent().deletingLastPathComponent()
                var cleanUp = true
                defer { if cleanUp { try? FileManager.default.removeItem(at: staging) } }
                guard deckDrafts.isEmpty else { throw unsaved }
                try ReleaseService.swapApp(installed, with: candidate)
                do {
                    let configuration = NSWorkspace.OpenConfiguration()
                    configuration.createsNewApplicationInstance = true
                    _ = try await NSWorkspace.shared.openApplication(at: installed, configuration: configuration)
                } catch {
                    cleanUp = false
                    try ReleaseService.swapApp(installed, with: candidate)
                    cleanUp = true
                    throw error
                }
                try? FileManager.default.removeItem(at: staging)
                NSApp.terminate(nil)
            } catch {
                report("Install Mac app update", error, fallback: error is PlayerError ? nil :
                       "The Mac app update could not be installed. Try again or ask the owner.")
            }
        }
    }

    func copyDetails() {
        guard let problem else { return }
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(problem.details, forType: .string)
    }

    func copyFirmwareDetails(_ result: String) {
        NSPasteboard.general.clearContents()
        let version = data?.info.version?.description ?? "unknown"
        NSPasteboard.general.setString("Player firmware \(version)\nLast update: \(result)", forType: .string)
    }

    private func begin(_ label: String) {
        busy = label
        problem = nil
        status = nil
    }

    private func report(_ operation: String, _ error: Error, fallback: String? = nil) {
        let underlying = error as NSError
        let message = fallback ?? ((error is PlayerError) ? error.localizedDescription
            : "Could not finish. Check that the player is still plugged in and has room, then try again.")
        problem = Problem(
            message: message,
            details: "\(operation)\nApp \(ReleaseService.installedVersion?.description ?? "unknown")\nmacOS \(ProcessInfo.processInfo.operatingSystemVersionString)\n\(message)\n\(underlying.domain) (\(underlying.code)): \(underlying.localizedDescription)"
        )
    }
}
