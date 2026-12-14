import AppKit
import PlayerCore
import SwiftUI
import UniformTypeIdentifiers

@MainActor
struct FlashcardsPage: View {
    @ObservedObject var model: PlayerModel
    @State private var namePrompt: NamePrompt?
    @State private var deletePrompt: DeletePrompt?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if let decks = model.data?.flashcardDecks {
                HStack {
                    Menu("New Deck") {
                        Button("Blank Deck…", action: newDeck)
                        Button(StarterDeck.name, action: addStarter)
                    }
                    .fixedSize()
                    .disabled(!model.canEdit || decks.count >= FlashcardCodec.maxDecks)
                    Spacer()
                    Text("\(decks.count) of \(FlashcardCodec.maxDecks) decks")
                        .font(.caption).foregroundStyle(.secondary)
                }
                if decks.isEmpty {
                    VStack(alignment: .leading, spacing: 8) {
                        Text("No decks yet").font(.title2.weight(.semibold))
                        Text("Make a blank deck or start with \(StarterDeck.cards.count) Honors Geometry cards.")
                            .foregroundStyle(.secondary)
                        Button("Add Geometry Starter", action: addStarter).disabled(!model.canEdit)
                    }
                    .frame(maxHeight: .infinity, alignment: .center)
                } else {
                    HStack(alignment: .top, spacing: 16) {
                        deckList(decks)
                        if let deck = decks.first(where: { $0.id == model.selectedDeck }) {
                            VStack(alignment: .leading, spacing: 10) {
                                HStack {
                                    Text(deck.name).font(.headline).lineLimit(1)
                                    Spacer()
                                    deckActions(deck).fixedSize()
                                }
                                if let cards = deck.cards {
                                    FlashcardEditor(model: model, deck: deck, saved: cards)
                                        .id(deck.id)
                                } else {
                                    Text("This deck could not be read. Check that it is UTF-8 and within the deck limits.")
                                        .foregroundStyle(.secondary)
                                        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                                }
                            }
                            .frame(maxWidth: .infinity)
                        }
                    }
                }
            } else {
                VStack(alignment: .leading, spacing: 8) {
                    Text("Could not read flashcard decks").font(.title2.weight(.semibold))
                    Text("Check the Player/cards folder on the player.").foregroundStyle(.secondary)
                    Button("Try Again") { model.reload() }.disabled(!model.canEdit)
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

    private func deckList(_ decks: [FlashcardDeck]) -> some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 4) {
                ForEach(decks) { deck in
                    let selected = deck.id == model.selectedDeck
                    Button { model.selectedDeck = deck.id } label: {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(deck.name).lineLimit(1)
                            if let cards = deck.cards {
                                Text("\(cards.count) \(cards.count == 1 ? "card" : "cards")")
                                    .font(.caption).foregroundStyle(.secondary)
                            } else {
                                Text("Unreadable deck").font(.caption).foregroundStyle(.secondary)
                            }
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(7)
                        .background(selected ? Color.accentColor.opacity(0.18) : Color.clear,
                                    in: RoundedRectangle(cornerRadius: 6))
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(selected ? .isSelected : [])
                }
            }
            .padding(6)
        }
        .frame(width: 158)
        .frame(maxHeight: .infinity)
        .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 8))
        .disabled(!model.canEdit)
    }

    private func newDeck() {
        namePrompt = NamePrompt(title: "New deck", initial: "") { name in
            model.edit("Create deck", selectingDeck: true) { card in
                let id = try card.createDeck(name)
                return ("Deck created.", id)
            }
        }
    }

    private func addStarter() {
        model.edit("Add Geometry starter", selectingDeck: true) { card in
            let id = try card.createDeck(StarterDeck.name, cards: StarterDeck.cards)
            return ("Geometry starter added.", id)
        }
    }

    private func deckActions(_ deck: FlashcardDeck) -> some View {
        Menu("Deck Actions") {
            Button("Rename…") {
                namePrompt = NamePrompt(title: "Rename deck", initial: deck.name) { name in
                    model.edit("Rename deck", selectingDeck: true) { card in
                        let id = try card.renameDeck(deck, to: name)
                        return ("Deck renamed.", id)
                    }
                }
            }
            .disabled(model.deckDrafts[deck.id] != nil)
            Button("Delete…", role: .destructive) {
                deletePrompt = DeletePrompt(title: "Delete “\(deck.name)”?",
                                            message: "This removes the deck and its study progress from the player.") {
                    model.edit("Delete deck") { card in
                        try card.deleteDeck(deck)
                        return ("Deck deleted.", nil)
                    }
                }
            }
        }
        .disabled(!model.canEdit)
    }
}

@MainActor
private struct FlashcardEditor: View {
    @ObservedObject var model: PlayerModel
    let deck: FlashcardDeck
    let saved: [Flashcard]
    @State private var importPrompt: CardImportPrompt?
    @State private var importError: String?

    private var cards: [Flashcard] { model.deckDrafts[deck.id] ?? saved }
    private var dirty: Bool { cards != saved }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Button("Add Card") { update(cards + [Flashcard(front: "", back: "")]) }
                    .disabled(cards.count >= FlashcardCodec.maxCards)
                Button("Paste Cards…") {
                    importPrompt = CardImportPrompt(text: NSPasteboard.general.string(forType: .string) ?? "",
                                                    format: .automatic)
                }
                .disabled(cards.count >= FlashcardCodec.maxCards)
                Button("Import…", action: pickFile)
                    .disabled(cards.count >= FlashcardCodec.maxCards)
                Spacer()
                Button("Save", action: save)
                    .buttonStyle(.borderedProminent)
                    .keyboardShortcut("s", modifiers: .command)
                    .disabled(!dirty)
            }

            HStack {
                Text("Front").frame(maxWidth: .infinity, alignment: .leading)
                Text("Back").frame(maxWidth: .infinity, alignment: .leading)
                Color.clear.frame(width: 29, height: 1)
            }
            .font(.caption.weight(.semibold)).foregroundStyle(.secondary)
            .padding(.horizontal, 6)

            ScrollView {
                LazyVStack(spacing: 6) {
                    ForEach(cards.indices, id: \.self) { index in
                        cardRow(index)
                    }
                }
                .padding(6)
            }
            .frame(maxHeight: .infinity)
            .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 8))
            .overlay {
                if cards.isEmpty {
                    Text("Add a card, paste text, or import a file.").foregroundStyle(.secondary)
                }
            }

            if cards.contains(where: \.hasUnsupportedCharacters) {
                Label("Some characters may not display on the player.", systemImage: "textformat")
                    .font(.caption).foregroundStyle(.secondary)
            }
            if let importError {
                Text(importError).font(.caption).foregroundStyle(.secondary)
            }
            HStack {
                Text("\(cards.count) of \(FlashcardCodec.maxCards) cards")
                    .font(.caption).foregroundStyle(.secondary)
                Spacer()
                if dirty {
                    Text("Unsaved changes").font(.caption).foregroundStyle(.secondary)
                    Button("Discard Changes") { update(saved) }
                }
            }
        }
        .disabled(!model.canEdit)
        .sheet(item: $importPrompt) { prompt in
            CardImportSheet(prompt: prompt, existing: cards) { added in
                update(cards + added)
            }
        }
    }

    private func cardField(_ title: String, _ text: Binding<String>, at index: Int) -> some View {
        TextEditor(text: text)
            .font(.body)
            .scrollContentBackground(.hidden)
            .padding(.vertical, 4)
            .frame(maxWidth: .infinity, minHeight: 58, maxHeight: 58)
            .background(Color(nsColor: .textBackgroundColor), in: RoundedRectangle(cornerRadius: 6))
            .overlay { RoundedRectangle(cornerRadius: 6).strokeBorder(.quaternary).allowsHitTesting(false) }
            .accessibilityLabel("Card \(index + 1) \(title)")
            .help(text.wrappedValue.isEmpty ? title : text.wrappedValue)
    }

    private func cardRow(_ index: Int) -> some View {
        HStack(alignment: .top, spacing: 8) {
            cardField("Front", side(\.front, at: index), at: index)
            cardField("Back", side(\.back, at: index), at: index)
            Menu {
                Button("Move Up") { move(index, by: -1) }.disabled(index == 0)
                Button("Move Down") { move(index, by: 1) }.disabled(index == cards.count - 1)
                Button("Remove Card", role: .destructive) {
                    var rows = cards
                    guard rows.indices.contains(index) else { return }
                    rows.remove(at: index)
                    update(rows)
                }
            } label: {
                Image(systemName: "ellipsis.circle").accessibilityLabel("Card \(index + 1) actions")
            }
            .menuStyle(.borderlessButton)
            .frame(width: 29)
        }
    }

    private func side(_ key: WritableKeyPath<Flashcard, String>, at index: Int) -> Binding<String> {
        Binding(
            get: { cards.indices.contains(index) ? cards[index][keyPath: key] : "" },
            set: { value in
                var rows = cards
                guard rows.indices.contains(index) else { return }
                rows[index][keyPath: key] = value
                update(rows)
            }
        )
    }

    private func move(_ index: Int, by offset: Int) {
        var rows = cards
        guard rows.indices.contains(index), rows.indices.contains(index + offset) else { return }
        rows.swapAt(index, index + offset)
        update(rows)
    }

    private func update(_ rows: [Flashcard]) {
        model.deckDrafts[deck.id] = rows == saved ? nil : rows
        importError = nil
    }

    private func save() {
        let rows = cards
        let deck = self.deck
        model.edit("Save flashcards") { card in
            try card.saveDeck(deck, cards: rows)
            return ("Deck saved.", nil)
        }
    }

    private func pickFile() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.utf8PlainText, .plainText, .commaSeparatedText]
        panel.canChooseDirectories = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do {
            let text = try FlashcardCodec.importText(from: url)
            importError = nil
            importPrompt = CardImportPrompt(text: text, format: url.pathExtension.lowercased() == "csv" ? .csv : .automatic)
        } catch {
            importError = error.localizedDescription
        }
    }
}

private struct CardImportPrompt: Identifiable {
    let id = UUID()
    let text: String
    let format: FlashcardFormat
}

@MainActor
private struct CardImportSheet: View {
    @Environment(\.dismiss) private var dismiss
    @State private var text: String
    @State private var format: FlashcardFormat
    @State private var preview: [Flashcard] = []
    @State private var issue: String?
    let existing: [Flashcard]
    let add: ([Flashcard]) -> Void

    init(prompt: CardImportPrompt, existing: [Flashcard], add: @escaping ([Flashcard]) -> Void) {
        _text = State(initialValue: prompt.text)
        _format = State(initialValue: prompt.format)
        self.existing = existing
        self.add = add
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Review Cards").font(.headline)
            Picker("Format", selection: $format) {
                ForEach(FlashcardFormat.allCases) { format in Text(format.rawValue).tag(format) }
            }
            TextEditor(text: $text)
                .font(.system(.body, design: .monospaced))
                .frame(height: 110)
                .border(Color.secondary.opacity(0.3))
                .accessibilityLabel("Card text")
            if let issue { Text(issue).foregroundStyle(.secondary) }
            if !preview.isEmpty {
                Text("\(preview.count) cards to add").font(.caption.weight(.semibold))
                HStack {
                    Text("Front").frame(maxWidth: .infinity, alignment: .leading)
                    Text("Back").frame(maxWidth: .infinity, alignment: .leading)
                }
                .font(.caption).foregroundStyle(.secondary)
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 6) {
                        ForEach(preview.indices, id: \.self) { index in
                            HStack(alignment: .top) {
                                Text(preview[index].front).frame(maxWidth: .infinity, alignment: .leading)
                                Text(preview[index].back).frame(maxWidth: .infinity, alignment: .leading)
                            }
                        }
                    }
                }
                .frame(height: 160)
            }
            HStack {
                Spacer()
                Button("Cancel") { dismiss() }.keyboardShortcut(.cancelAction)
                Button("Preview", action: review)
                Button("Add Cards") {
                    add(preview)
                    dismiss()
                }
                .disabled(preview.isEmpty || issue != nil)
            }
        }
        .padding(24)
        .frame(width: 520)
        .onChange(of: text) { _ in reset() }
        .onChange(of: format) { _ in reset() }
    }

    private func reset() {
        preview = []
        issue = nil
    }

    private func review() {
        reset()
        do {
            preview = try FlashcardCodec.parse(text, format: format)
            if preview.isEmpty {
                issue = "No cards found. Use one term and definition per row."
            } else {
                _ = try FlashcardCodec.encode(existing + preview)
            }
        } catch {
            issue = error.localizedDescription
        }
    }
}
