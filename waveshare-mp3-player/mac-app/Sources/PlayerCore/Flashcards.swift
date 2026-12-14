import Foundation

public struct Flashcard: Equatable, Sendable {
    public var front: String
    public var back: String

    public init(front: String, back: String) {
        self.front = front
        self.back = back
    }

    public var hasUnsupportedCharacters: Bool {
        [front, back].contains { side in
            side.precomposedStringWithCanonicalMapping.unicodeScalars.contains { scalar in
                switch scalar.value {
                case 10, 13, 32...126, 160...255: return false
                default: return !"‘’“”–—−×÷±°²³πθ√∠△≅≈≠≤≥∞→·".unicodeScalars.contains(scalar)
                }
            }
        }
    }
}

public struct FlashcardDeck: Identifiable, Equatable, Sendable {
    public let filename: String
    public let cards: [Flashcard]?
    public var id: String { filename }
    public var name: String { String(filename.dropLast(4)) }
}

public enum FlashcardFormat: String, CaseIterable, Identifiable {
    case automatic = "Automatic"
    case tabs = "Tab separated"
    case csv = "CSV"
    case dash = "Dash separated"
    case player = "Player deck"

    public var id: Self { self }
}

public enum FlashcardCodec {
    public static let maxDecks = 60
    public static let maxCards = 500
    public static let maxBytes = 64 * 1024

    public static func decode(_ data: Data) throws -> [Flashcard] {
        try checkSize(data.count)
        let cards = separated(normalizeLines(try utf8(data)), by: "\t").map {
            Flashcard(front: unescape($0.front), back: unescape($0.back))
        }
        try checkCount(cards.count)
        return cards
    }

    public static func encode(_ cards: [Flashcard]) throws -> Data {
        try checkCount(cards.count)
        var data = Data()
        for card in cards {
            guard !isBlank(card.front) || !isBlank(card.back) else {
                throw PlayerError.invalid("Fill in or remove blank cards before saving.")
            }
            guard !card.front.utf8.contains(9), !card.back.utf8.contains(9) else {
                throw PlayerError.invalid("Replace tabs inside a card with spaces before saving.")
            }
            let line = escape(card.front) + "\t" + escape(card.back) + "\n"
            try checkSize(data.count + line.utf8.count)
            data.append(contentsOf: line.utf8)
        }
        return data
    }

    public static func importText(from url: URL) throws -> String {
        try utf8(Data(contentsOf: url))
    }

    public static func parse(_ text: String, format: FlashcardFormat = .automatic) throws -> [Flashcard] {
        let clean = normalizeLines(text)
        let first = clean.split(separator: "\n").first {
            $0.contains("\t") || $0.contains(",") || $0.contains(" - ")
        } ?? ""
        let selected: FlashcardFormat
        if format != .automatic {
            selected = format
        } else if first.contains("\t") {
            selected = .tabs
        } else if let dash = first.range(of: " - "),
                  first.range(of: ",").map({ dash.lowerBound < $0.lowerBound }) ?? true,
                  !first.hasPrefix("\"") {
            selected = .dash
        } else {
            selected = .csv
        }
        let cards: [Flashcard]
        switch selected {
        case .tabs: cards = separated(clean, by: "\t")
        case .dash: cards = separated(clean, by: " - ")
        case .csv, .automatic: cards = try csv(clean)
        case .player: return try decode(Data(text.utf8))
        }
        _ = try encode(cards)
        return cards
    }

    private static func utf8(_ data: Data) throws -> String {
        guard let text = String(data: data, encoding: .utf8) else {
            throw PlayerError.invalid("Choose a text file saved as UTF-8.")
        }
        return text
    }

    private static func checkSize(_ count: Int) throws {
        guard count <= maxBytes else { throw PlayerError.limit("A deck can use up to 64 KB.") }
    }

    private static func checkCount(_ count: Int) throws {
        guard count <= maxCards else { throw PlayerError.limit("A deck can hold up to \(maxCards) cards.") }
    }

    private static func isBlank(_ text: String) -> Bool {
        text.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
    }

    private static func normalizeLines(_ text: String) -> String {
        let clean = text.hasPrefix("\u{FEFF}") ? String(text.dropFirst()) : text
        return normalizeNewlines(clean)
    }

    private static func normalizeNewlines(_ text: String) -> String {
        text.replacingOccurrences(of: "\r\n", with: "\n").replacingOccurrences(of: "\r", with: "\n")
    }

    private static func escape(_ text: String) -> String {
        normalizeNewlines(text.precomposedStringWithCanonicalMapping)
            .replacingOccurrences(of: "\\", with: "\\\\")
            .replacingOccurrences(of: "\n", with: "\\n")
    }

    private static func unescape(_ text: String) -> String {
        var result = ""
        var escaped = false
        for scalar in text.unicodeScalars {
            if escaped {
                if scalar == "n" {
                    result.append("\n")
                } else {
                    if scalar != "\\" { result.append("\\") }
                    result.unicodeScalars.append(scalar)
                }
                escaped = false
            } else if scalar == "\\" {
                escaped = true
            } else {
                result.unicodeScalars.append(scalar)
            }
        }
        if escaped { result.append("\\") }
        return result
    }

    private static func separated(_ text: String, by delimiter: String) -> [Flashcard] {
        text.components(separatedBy: "\n").compactMap { line in
            guard !isBlank(line), let split = line.range(of: delimiter) else { return nil }
            return Flashcard(front: String(line[..<split.lowerBound]), back: String(line[split.upperBound...]))
        }
    }

    private static func csv(_ text: String) throws -> [Flashcard] {
        enum FieldState { case plain, quoted, closed }
        let malformed = PlayerError.invalid("Use two CSV columns per card. Put fields containing commas or line breaks in quotes.")
        var state = FieldState.plain
        var field = ""
        var front: String?
        var cards: [Flashcard] = []

        for scalar in text.unicodeScalars {
            switch (state, scalar) {
            case (.quoted, "\""): state = .closed
            case (.quoted, _): field.unicodeScalars.append(scalar)
            case (.closed, "\""):
                field.append("\"")
                state = .quoted
            case (.plain, "\"") where field.isEmpty: state = .quoted
            case (_, ","):
                guard front == nil else { throw malformed }
                front = field
                field = ""
                state = .plain
            case (_, "\n"):
                if let front, !isBlank(front) || !isBlank(field) {
                    cards.append(Flashcard(front: front, back: field))
                }
                front = nil
                field = ""
                state = .plain
            case (.plain, _): field.unicodeScalars.append(scalar)
            case (.closed, _): throw malformed
            }
        }
        guard state != .quoted else { throw malformed }
        if let front, !isBlank(front) || !isBlank(field) {
            cards.append(Flashcard(front: front, back: field))
        }
        return cards
    }
}
