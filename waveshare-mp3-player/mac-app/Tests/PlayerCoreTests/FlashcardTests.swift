import Foundation
import PlayerCore
import XCTest

final class FlashcardTests: XCTestCase {
    func testDeckRoundTripAndEscapes() throws {
        let cards = [
            Flashcard(front: "Café\nÉtude", back: #"C:\Notes\new"#),
            Flashcard(front: #"Literal \n and \\"#, back: "Line 1\nLine 2"),
            Flashcard(front: "Dashes – and —", back: "“Quotes” and √2")
        ]
        let encoded = try FlashcardCodec.encode(cards)
        let text = try XCTUnwrap(String(data: encoded, encoding: .utf8))
        let expected = #"Café\nÉtude"# + "\t" + #"C:\\Notes\\new"#
        XCTAssertEqual(text.components(separatedBy: "\n").first, expected)
        XCTAssertEqual(try FlashcardCodec.decode(encoded), cards)
        XCTAssertEqual(try FlashcardCodec.decode(Data()), [])
        let mixed = "\u{FEFF}\r\nIgnore me\r\nA\tB\r\n\r\n \t \r\n" + #"C\q"# + "\tD\\"
        XCTAssertEqual(try FlashcardCodec.decode(Data(mixed.utf8)), [
            Flashcard(front: "A", back: "B"),
            Flashcard(front: #"C\q"#, back: "D\\")
        ])
        XCTAssertThrowsError(try FlashcardCodec.decode(Data([0xFF])))
    }

    func testQuizletAndDashPaste() throws {
        let quizlet = "\u{FEFF}\r\nCafé\tCoffee, in French\r\nFolder\t" + #"C:\Notes\new"# + "\r\n"
        XCTAssertEqual(try FlashcardCodec.parse(quizlet), [
            Flashcard(front: "Café", back: "Coffee, in French"),
            Flashcard(front: "Folder", back: #"C:\Notes\new"#)
        ])
        XCTAssertEqual(try FlashcardCodec.parse("Unmatched heading\r\nSSS - Side, side, side\r\n"), [
            Flashcard(front: "SSS", back: "Side, side, side")
        ])
        XCTAssertEqual(try FlashcardCodec.parse("A\tB\\nC", format: .player), [
            Flashcard(front: "A", back: "B\nC")
        ])
    }

    func testQuotedCSVWithCRLFAndAccents() throws {
        let csv = "\"Bonjour, monsieur\",\"He said \"\"salut\"\"\r\nAu revoir.\"\r\nÉté,Summer\r\n"
        let expected = [
            Flashcard(front: "Bonjour, monsieur", back: "He said \"salut\"\nAu revoir."),
            Flashcard(front: "Été", back: "Summer")
        ]
        XCTAssertEqual(try FlashcardCodec.parse(csv, format: .csv), expected)
        XCTAssertEqual(try FlashcardCodec.parse(csv), expected)
        XCTAssertEqual(try FlashcardCodec.parse("Radius,Center to circle"), [
            Flashcard(front: "Radius", back: "Center to circle")
        ])
        XCTAssertThrowsError(try FlashcardCodec.parse("A,\"Missing close", format: .csv))
        XCTAssertThrowsError(try FlashcardCodec.parse("A,B,C", format: .csv))
        let file = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".csv")
        defer { try? FileManager.default.removeItem(at: file) }
        try Data(csv.utf8).write(to: file)
        XCTAssertEqual(try FlashcardCodec.parse(FlashcardCodec.importText(from: file), format: .csv), expected)
    }

    func testCardAndByteLimits() throws {
        let row = Flashcard(front: "A", back: "B")
        let maxRows = Array(repeating: row, count: 500)
        XCTAssertEqual(try FlashcardCodec.decode(FlashcardCodec.encode(maxRows)), maxRows)
        XCTAssertThrowsError(try FlashcardCodec.encode(maxRows + [row]))
        XCTAssertThrowsError(try FlashcardCodec.decode(Data(String(repeating: "A\tB\n", count: 501).utf8)))
        XCTAssertThrowsError(try FlashcardCodec.parse(String(repeating: "A\tB\n", count: 501)))
        let exact = Flashcard(front: String(repeating: "é", count: 32767), back: "")
        let bytes = try FlashcardCodec.encode([exact])
        XCTAssertEqual(bytes.count, 65536)
        XCTAssertEqual(try FlashcardCodec.decode(bytes), [exact])
        XCTAssertThrowsError(try FlashcardCodec.encode([Flashcard(front: exact.front, back: "X")]))
        XCTAssertThrowsError(try FlashcardCodec.decode(bytes + Data([32])))
        XCTAssertThrowsError(try FlashcardCodec.encode([Flashcard(front: "A\tB", back: "C")]))
    }

    func testStarterAndFontWarning() throws {
        let cards = StarterDeck.cards
        XCTAssertTrue((65...80).contains(cards.count))
        XCTAssertTrue(cards.allSatisfy { !$0.front.isEmpty && !$0.back.isEmpty })
        XCTAssertTrue(cards.allSatisfy { $0.front.count <= 90 && $0.back.count <= 90 && !$0.hasUnsupportedCharacters })
        XCTAssertEqual(Set(cards.map(\.front)).count, cards.count)
        XCTAssertEqual(try FlashcardCodec.decode(FlashcardCodec.encode(cards)), cards)
        XCTAssertFalse(Flashcard(front: "Été – “ça”", back: "π × √2 ≈ 4.44").hasUnsupportedCharacters)
        XCTAssertTrue(Flashcard(front: "Geometry 📐", back: "A").hasUnsupportedCharacters)
    }

    func testCreateRenameAndDeleteKeepProgressInStep() throws {
        let card = try fakeCard()
        let fm = FileManager.default
        let folder = card.root.appendingPathComponent("Player/cards")
        let progress = folder.appendingPathComponent("progress")
        XCTAssertEqual(try card.snapshot().flashcardDecks, [])
        XCTAssertFalse(fm.fileExists(atPath: folder.path))

        let cards = [Flashcard(front: "Angle", back: "Rayon")]
        let name = try card.createDeck("Été: Demain.", cards: cards)
        XCTAssertEqual(name, "Été- Demain.txt")
        let deck = try XCTUnwrap(card.flashcardDecks().first)
        XCTAssertEqual(deck.cards, cards)
        XCTAssertFalse(fm.fileExists(atPath: progress.path))
        try fm.createDirectory(at: progress, withIntermediateDirectories: false)
        let original = progress.appendingPathComponent(name)
        let progressBytes = Data("progress data\n".utf8)
        try progressBytes.write(to: original)
        let unrelated = progress.appendingPathComponent("Unrelated.txt")
        try progressBytes.write(to: unrelated)
        let other = try card.createDeck("Other")
        XCTAssertThrowsError(try card.createDeck("other"))
        XCTAssertThrowsError(try card.renameDeck(deck, to: "OTHER"))
        XCTAssertThrowsError(try card.renameDeck(deck, to: "Unrelated"))
        let revised = [Flashcard(front: "Prism", back: "V = Bh")]
        try card.saveDeck(deck, cards: revised)
        XCTAssertEqual(try Data(contentsOf: original), progressBytes)
        XCTAssertEqual(try card.flashcardDecks().first { $0.id == name }?.cards, revised)

        let renamed = try card.renameDeck(deck, to: "Angles")
        let renamedProgress = progress.appendingPathComponent(renamed)
        XCTAssertEqual(renamed, "Angles.txt")
        XCTAssertFalse(fm.fileExists(atPath: original.path))
        XCTAssertFalse(fm.fileExists(atPath: folder.appendingPathComponent(name).path))
        XCTAssertEqual(try Data(contentsOf: renamedProgress), progressBytes)
        let current = try XCTUnwrap(card.flashcardDecks().first { $0.id == renamed })
        XCTAssertEqual(current.cards, revised)
        XCTAssertEqual(try card.renameDeck(current, to: "ANGLES"), "ANGLES.txt")
        let cased = try XCTUnwrap(card.flashcardDecks().first { $0.id == "ANGLES.txt" })
        let casedProgress = progress.appendingPathComponent(cased.id)
        XCTAssertEqual(try Data(contentsOf: casedProgress), progressBytes)
        XCTAssertEqual(Set(try fm.contentsOfDirectory(atPath: progress.path)), ["ANGLES.txt", "Unrelated.txt"])
        try card.deleteDeck(cased)
        XCTAssertFalse(fm.fileExists(atPath: casedProgress.path))
        XCTAssertEqual(try card.flashcardDecks().map(\.id), [other])
        XCTAssertEqual(try fm.contentsOfDirectory(atPath: progress.path), ["Unrelated.txt"])
        let remaining = try XCTUnwrap(card.flashcardDecks().first)
        try card.deleteDeck(remaining)
        XCTAssertEqual(try card.flashcardDecks(), [])
        XCTAssertEqual(try Data(contentsOf: unrelated), progressBytes)
    }

    func testDeckLimit() throws {
        let card = try fakeCard()
        for number in 1...60 { _ = try card.createDeck("Deck \(number)") }
        XCTAssertEqual(try card.flashcardDecks().count, 60)
        XCTAssertThrowsError(try card.createDeck("Deck 61"))
        let first = try XCTUnwrap(card.flashcardDecks().first)
        try card.deleteDeck(first)
        XCTAssertEqual(try card.createDeck("Deck 61"), "Deck 61.txt")
    }

    private func fakeCard() throws -> PlayerCard {
        let fm = FileManager.default
        let root = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        try fm.createDirectory(at: root, withIntermediateDirectories: false)
        addTeardownBlock { try FileManager.default.removeItem(at: root) }
        try Data().write(to: root.appendingPathComponent(PlayerCard.marker))
        return try PlayerCard(root: root)
    }
}
