import AppKit
import PlayerCore
import SwiftUI

@MainActor
final class YouTubeConverter: ObservableObject {
    enum Stage {
        case idle, preparing, downloading(Double), converting, finished(URL), failed(String)
    }

    @Published var link = "" {
        didSet { if !busy && link != oldValue { stage = .idle } }
    }
    @Published private(set) var stage = Stage.idle

    var busy: Bool {
        switch stage {
        case .preparing, .downloading, .converting: return true
        case .idle, .finished, .failed: return false
        }
    }

    func convert() {
        guard !busy else { return }
        let link = self.link
        stage = .preparing
        Task {
            do {
                let video = try YouTubeVideo(link)
                let tools = try await ConversionTools.prepare()
                stage = .downloading(0)
                let file = try await Task.detached(priority: .userInitiated) {
                    try video.convert(tools: tools) { value in
                        Task { @MainActor in self.show(value) }
                    }
                }.value
                stage = .finished(file)
            } catch {
                stage = .failed(error.localizedDescription)
            }
        }
    }

    private func show(_ value: Double) {
        guard busy else { return }
        stage = value < 1 ? .downloading(value) : .converting
    }
}

@MainActor
struct YouTubePage: View {
    @ObservedObject var model: PlayerModel
    @ObservedObject var converter: YouTubeConverter

    var body: some View {
        VStack(spacing: 18) {
            HStack(spacing: 20) {
                Image(systemName: "play.rectangle.fill").foregroundStyle(Color.punch)
                Image(systemName: "arrow.right").font(.title2).foregroundStyle(.secondary)
                Image(systemName: "waveform").foregroundStyle(Color.lagoon)
                Image(systemName: "arrow.right").font(.title2).foregroundStyle(.secondary)
                RecordArt(color: .mango).frame(width: 60, height: 60)
            }
            .font(.system(size: 44, weight: .bold))
            .accessibilityHidden(true)
            VStack(spacing: 6) {
                Text("Save a song from YouTube")
                    .font(.system(.title, design: .rounded).weight(.bold))
                Text("Save one MP3 to Downloads, then choose whether to send it to your player.")
                    .foregroundStyle(.secondary)
                    .multilineTextAlignment(.center)
            }
            HStack(spacing: 10) {
                TextField("Paste a YouTube video link", text: $converter.link)
                    .textFieldStyle(.roundedBorder)
                    .controlSize(.large)
                    .accessibilityLabel("YouTube video link")
                    .onSubmit { converter.convert() }
                Button { converter.convert() } label: { Label("Convert to MP3", systemImage: "waveform") }
                    .buttonStyle(PrimaryAction())
                    .disabled(converter.link.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
            }
            .disabled(converter.busy || model.busy != nil)
            progress
            Text("Only convert audio you have permission to download.\nFirst use downloads up to 135 MB of tools to this Mac.")
                .font(.callout).foregroundStyle(.secondary)
                .multilineTextAlignment(.center)
        }
        .frame(maxWidth: 580)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    @ViewBuilder private var progress: some View {
        switch converter.stage {
        case .idle:
            EmptyView()
        case .preparing:
            ProgressView("Getting ready…").progressViewStyle(.linear)
        case let .downloading(value):
            ProgressView("Downloading…", value: value)
        case .converting:
            ProgressView("Converting to MP3…").progressViewStyle(.linear)
        case let .failed(message):
            Label(message, systemImage: "exclamationmark.circle")
                .fixedSize(horizontal: false, vertical: true)
                .textSelection(.enabled)
        case let .finished(file):
            GroupBox {
                VStack(alignment: .leading, spacing: 10) {
                    Label("Saved to Downloads", systemImage: "checkmark.circle").font(.headline)
                    Text(file.lastPathComponent).textSelection(.enabled)
                    HStack {
                        Button("Send to Player") { model.importFiles([file]) }
                            .buttonStyle(PrimaryAction())
                            .disabled(!model.canEdit)
                        Button("Show in Finder") { NSWorkspace.shared.activateFileViewerSelecting([file]) }
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(8)
            }
        }
    }
}
