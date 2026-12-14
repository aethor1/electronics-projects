import AppKit
import PlayerCore
import SwiftUI

@MainActor
struct PlayerPage: View {
    @ObservedObject var model: PlayerModel
    let data: CardSnapshot
    @State private var draft: PlayerCore.Settings
    @State private var choice: String
    @State private var custom: Color

    init(model: PlayerModel, data: CardSnapshot) {
        self.model = model
        self.data = data
        _draft = State(initialValue: data.settings)
        let current = data.settings.theme
        let preset = Theme.presets.first { Theme(accent: $0.accent) == current }
        _choice = State(initialValue: current == nil ? "Default Purple" : (preset?.name ?? "Custom"))
        _custom = State(initialValue: Color(rgb: current?["accent"] ?? Theme.purple["accent"]))
    }

    private var visibleGames: [Game] {
        guard let ids = draft.apps else { return data.info.games }
        let games = Dictionary(uniqueKeysWithValues: data.info.games.map { ($0.id, $0) })
        return ids.compactMap { games[$0] }
    }

    private var hiddenGames: [Game] {
        data.info.games.filter { !visibleGames.contains($0) }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            ScrollView {
                HStack(alignment: .top, spacing: 24) {
                    VStack(alignment: .leading, spacing: 16) {
                        Text("Playback").font(.headline)
                        Toggle("Show the play queue", isOn: $draft.queue)
                        Toggle("Allow deleting songs on the player", isOn: $draft.delete)
                        Divider()
                        VStack(alignment: .leading, spacing: 4) {
                            Text("Apps").font(.headline)
                            if !data.info.games.isEmpty {
                                Text("Check the apps you want. Drag to change their order.")
                                    .foregroundStyle(.secondary)
                            }
                        }
                        if data.info.games.isEmpty {
                            Text(data.info.version == nil ? "Update the player to manage apps." : "This player has no apps.")
                                .foregroundStyle(.secondary)
                        }
                        ForEach(visibleGames) { game in
                            HStack {
                                Image(systemName: "line.3.horizontal").foregroundStyle(.secondary)
                                Toggle(game.name, isOn: gameBinding(game))
                                Spacer()
                                Button {
                                    move(game.id, by: -1)
                                } label: { Image(systemName: "arrow.up") }
                                    .accessibilityLabel("Move \(game.name) up")
                                    .disabled(visibleGames.first == game)
                                Button {
                                    move(game.id, by: 1)
                                } label: { Image(systemName: "arrow.down") }
                                    .accessibilityLabel("Move \(game.name) down")
                                    .disabled(visibleGames.last == game)
                            }
                            .contentShape(Rectangle())
                            .draggable("game:" + game.id)
                            .dropDestination(for: String.self) { items, _ in
                                reorder(items, before: game.id)
                            }
                        }
                        ForEach(hiddenGames) { game in Toggle(game.name, isOn: gameBinding(game)) }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    VStack(alignment: .leading, spacing: 14) {
                        Text("Appearance").font(.headline)
                        Picker("Theme", selection: $choice) {
                            Text("Default Purple").tag("Default Purple")
                            ForEach(Theme.presets.map(\.name), id: \.self) { Text($0).tag($0) }
                            Text("Custom").tag("Custom")
                        }
                        if choice == "Custom" {
                            ColorPicker("Accent colour", selection: $custom, supportsOpacity: false)
                        }
                        NowPlayingPreview(theme: draft.theme ?? .purple)
                    }
                    .frame(width: 286)
                }
                .padding(.bottom, 8)
            }
            .disabled(model.busy != nil)
            HStack {
                Text("Save, then eject to apply changes.").foregroundStyle(.secondary)
                Spacer()
                Button("Save to Player") {
                    let settings = draft
                    model.edit("Save settings") { card in
                        try card.saveSettings(settings)
                        return ("Settings saved. Eject the player to apply them.", nil)
                    }
                }
                .buttonStyle(.borderedProminent)
                .keyboardShortcut("s", modifiers: .command)
                .disabled(!model.canEdit || data.settings.text() == draft.text())
            }
        }
        .onChange(of: choice) { updateTheme($0) }
        .onChange(of: custom) { _ in if choice == "Custom" { updateTheme(choice) } }
    }

    private func gameBinding(_ game: Game) -> Binding<Bool> {
        Binding {
            visibleGames.contains(game)
        } set: { show in
            var games = visibleGames.map(\.id)
            games.removeAll { $0 == game.id }
            if show { games.append(game.id) }
            draft.apps = games
        }
    }

    private func move(_ id: String, by offset: Int) {
        var ids = visibleGames.map(\.id)
        guard let source = ids.firstIndex(of: id), ids.indices.contains(source + offset) else { return }
        ids.swapAt(source, source + offset)
        draft.apps = ids
    }

    private func reorder(_ items: [String], before target: String) -> Bool {
        guard let item = items.first, item.hasPrefix("game:") else { return false }
        let source = String(item.dropFirst(5))
        var ids = visibleGames.map(\.id)
        guard let from = ids.firstIndex(of: source), let to = ids.firstIndex(of: target) else { return false }
        if from != to {
            ids.remove(at: from)
            ids.insert(source, at: to)
            draft.apps = ids
        }
        return true
    }

    private func updateTheme(_ selection: String) {
        if selection == "Default Purple" {
            draft.theme = nil
        } else if let preset = Theme.presets.first(where: { $0.name == selection }) {
            draft.theme = Theme(accent: preset.accent)
        } else if let color = NSColor(custom).usingColorSpace(.sRGB) {
            let red = UInt32((min(1, max(0, color.redComponent)) * 255).rounded())
            let green = UInt32((min(1, max(0, color.greenComponent)) * 255).rounded())
            let blue = UInt32((min(1, max(0, color.blueComponent)) * 255).rounded())
            draft.theme = Theme(accent: red << 16 | green << 8 | blue)
        }
    }
}

private struct NowPlayingPreview: View {
    let theme: Theme

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text("NOW PLAYING")
                Spacer()
                Image(systemName: "battery.75percent")
            }
            .font(.system(.caption, design: .monospaced).bold())
            .foregroundStyle(Color(rgb: theme["hi"]))
            VStack(alignment: .leading, spacing: 7) {
                Text("PLAYING").font(.system(.caption2, design: .monospaced))
                    .foregroundStyle(Color(rgb: theme["cardDim"]))
                Text("Valentine").font(.title2.bold()).foregroundStyle(Color(rgb: theme["cardInk"]))
                Text("Laufey").font(.subheadline).foregroundStyle(Color(rgb: theme["cardDim"]))
                Capsule().fill(Color(rgb: theme["cardMid"]))
                    .overlay(alignment: .leading) {
                        Capsule().fill(Color(rgb: theme["cardInk"])).frame(width: 76)
                    }
                    .frame(height: 5)
                    .padding(.top, 5)
                HStack {
                    Text("0:51")
                    Spacer()
                    Text("2:48")
                }
                .font(.system(.caption2, design: .monospaced))
                .foregroundStyle(Color(rgb: theme["cardInk"]))
            }
            .padding(12)
            .background(Color(rgb: theme["card"]), in: RoundedRectangle(cornerRadius: 9))
            HStack {
                Image(systemName: "backward.end.fill")
                Spacer()
                Image(systemName: "pause.fill")
                    .padding(9)
                    .background(Color(rgb: theme["accent"]), in: Circle())
                Spacer()
                Image(systemName: "forward.end.fill")
            }
            .padding(.horizontal, 22)
            .foregroundStyle(Color(rgb: theme["ink"]))
        }
        .padding(14)
        .background(Color(rgb: theme["body"]), in: RoundedRectangle(cornerRadius: 14))
        .accessibilityElement(children: .combine)
        .accessibilityLabel("Now Playing theme preview for Valentine by Laufey")
    }
}

private extension Color {
    init(rgb: UInt32) {
        self.init(.sRGB, red: Double((rgb >> 16) & 255) / 255,
                  green: Double((rgb >> 8) & 255) / 255, blue: Double(rgb & 255) / 255, opacity: 1)
    }
}
