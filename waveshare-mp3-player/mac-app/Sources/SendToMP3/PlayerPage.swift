import AppKit
import PlayerCore
import SwiftUI

@MainActor
struct PlayerPage: View {
    @ObservedObject var model: PlayerModel
    let data: CardSnapshot
    @State private var draft: PlayerCore.Settings
    @State private var school: Bool
    @State private var choice: String
    @State private var custom: Color

    init(model: PlayerModel, data: CardSnapshot) {
        self.model = model
        self.data = data
        _draft = State(initialValue: data.settings)
        _school = State(initialValue: data.info.games.isEmpty)
        let current = data.settings.theme
        let preset = Theme.presets.first { Theme(accent: $0.accent) == current }
        _choice = State(initialValue: current == nil ? "Default Purple" : (preset?.name ?? "Custom"))
        _custom = State(initialValue: Color(rgb: current?["accent"] ?? Theme.purple["accent"]))
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            ScrollView {
                HStack(alignment: .top, spacing: 24) {
                    VStack(alignment: .leading, spacing: 16) {
                        VStack(alignment: .leading, spacing: 10) {
                            Text("Playback").font(.headline)
                            Toggle("Show the play queue", isOn: $draft.queue)
                            Toggle("Allow deleting songs on the player", isOn: $draft.delete)
                        }
                        Divider()
                        if data.info.apps.isEmpty {
                            VStack(alignment: .leading, spacing: 4) {
                                Text("Apps").font(.headline)
                                Text(data.info.version == nil ? "Update the player to manage apps." : "This player has no apps.")
                                    .foregroundStyle(.secondary)
                            }
                        } else {
                            if !data.info.games.isEmpty && !data.info.school.isEmpty {
                                Picker("Apps", selection: $school) {
                                    Text("Games").tag(false)
                                    Text("School").tag(true)
                                }
                                .pickerStyle(.segmented)
                                .labelsHidden()
                            } else {
                                Text(school ? "School" : "Games").font(.headline)
                            }
                            appList
                        }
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

    private var appList: some View {
        let visible = draft.visibleApps(in: data.info, school: school)
        let hidden = draft.hiddenApps(in: data.info, school: school)
        let prefix = school ? "school:" : "game:"
        return VStack(alignment: .leading, spacing: 8) {
            Text("Check the apps you want. Drag to change their order.")
                .foregroundStyle(.secondary)
            ForEach(visible) { item in
                HStack {
                    Image(systemName: "line.3.horizontal").foregroundStyle(.secondary)
                    Toggle(item.name, isOn: appBinding(item))
                    Spacer()
                    Button {
                        draft.moveApp(item.id, by: -1, in: data.info)
                    } label: { Image(systemName: "arrow.up") }
                        .accessibilityLabel("Move \(item.name) up")
                        .disabled(visible.first == item)
                    Button {
                        draft.moveApp(item.id, by: 1, in: data.info)
                    } label: { Image(systemName: "arrow.down") }
                        .accessibilityLabel("Move \(item.name) down")
                        .disabled(visible.last == item)
                }
                .contentShape(Rectangle())
                .draggable(prefix + item.id)
                .dropDestination(for: String.self) { items, _ in
                    guard let first = items.first, first.hasPrefix(prefix) else { return false }
                    return draft.reorderApp(String(first.dropFirst(prefix.count)), onto: item.id, in: data.info)
                }
            }
            ForEach(hidden) { item in Toggle(item.name, isOn: appBinding(item)) }
        }
    }

    private func appBinding(_ item: Game) -> Binding<Bool> {
        Binding {
            draft.visibleApps(in: data.info, school: item.school).contains(item)
        } set: { show in
            draft.setApp(item.id, visible: show, in: data.info)
        }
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
            ZStack {
                HStack {
                    Image(systemName: "backward.end.fill")
                    Spacer()
                    Image(systemName: "forward.end.fill")
                }
                HStack(spacing: 2) {
                    RoundedRectangle(cornerRadius: 1).fill(Color(rgb: theme["ink"])).frame(width: 3, height: 10)
                    RoundedRectangle(cornerRadius: 1).fill(Color(rgb: theme["ink"])).frame(width: 3, height: 10)
                }
                .frame(width: 30, height: 30)
                .background(Color(rgb: theme["accent"]), in: Circle())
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
