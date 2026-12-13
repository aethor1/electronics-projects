import Foundation

public struct Theme: Equatable, Sendable {
    public static let names = [
        "body", "panel", "panelHi", "line", "ink", "muted", "hi",
        "card", "cardMid", "cardDim", "cardInk", "accent", "accentDown", "danger"
    ]
    private let values: [UInt32]

    private init(_ values: [UInt32]) { self.values = values }

    public subscript(_ name: String) -> UInt32 {
        guard let index = Self.names.firstIndex(of: name) else { return 0 }
        return values[index]
    }

    public static let purple = Theme([
        0x12072B, 0x1E0E45, 0x321A6B, 0x3A2178, 0xF4EEFF, 0x9C86CC, 0xC9A6FF,
        0x43179B, 0x6A3BC9, 0xC3A5FF, 0xFFFFFF, 0x7C2DF2, 0x5B1CC0, 0xFF5C8A
    ])

    public static let presets: [(name: String, accent: UInt32)] = [
        ("Ocean", 0x248BF2), ("Mint", 0x17BD94), ("Rose", 0xE7538F),
        ("Sunset", 0xF18045), ("Gold", 0xE3B447), ("Slate", 0x829CC5)
    ]

    init?(fields: [String: String]) {
        let colors = Self.names.compactMap { name -> UInt32? in
            guard let value = fields["color." + name], value.utf8.count == 6,
                  value.utf8.allSatisfy({ (48...57).contains($0) || (65...70).contains($0) || (97...102).contains($0) }) else {
                return nil
            }
            return UInt32(value, radix: 16)
        }
        guard colors.count == Self.names.count else { return nil }
        values = colors
    }

    public init(accent: UInt32) {
        let accent = accent & 0xFFFFFF
        let body = Self.mix(0x0B1020, accent, 0.09)
        let panel = Self.mix(0x101625, accent, 0.15)
        let panelHi = Self.mix(0x141B2B, accent, 0.24)
        let card = Self.mix(0x0B1120, accent, 0.34)
        let cardDim = Self.mix(0xFFFFFF, accent, 0.19)
        let baseAccent = Self.contrast(accent, panelHi) < 1.5 ? Self.mix(accent, 0xFFFFFF, 0.27) : accent
        let button = Self.buttonColor(baseAccent)
        values = [
            body, panel, panelHi, Self.mix(panelHi, 0xFFFFFF, 0.19),
            0xFFFFFF, 0xD4DAE8, Self.legible(accent, on: panelHi),
            card, Self.mix(card, 0xFFFFFF, 0.24), cardDim, 0xFFFFFF,
            button, Self.mix(button, 0x000000, 0.20), 0xFF9CB6
        ]
    }

    private static func mix(_ first: UInt32, _ second: UInt32, _ weight: Double) -> UInt32 {
        [16, 8, 0].reduce(UInt32(0)) { result, shift in
            let a = Double((first >> shift) & 255)
            let b = Double((second >> shift) & 255)
            return result | (UInt32((a + (b - a) * weight).rounded()) << shift)
        }
    }

    private static func legible(_ color: UInt32, on background: UInt32) -> UInt32 {
        for step in 0...20 {
            let candidate = mix(color, 0xFFFFFF, Double(step) / 20)
            if contrast(candidate, background) >= 4.5 { return candidate }
        }
        return 0xFFFFFF
    }

    private static func buttonColor(_ color: UInt32) -> UInt32 {
        for step in 0...20 {
            let candidate = mix(color, 0x000000, Double(step) / 20)
            if contrast(0xFFFFFF, candidate) >= 4.5 { return candidate }
        }
        return 0x000000
    }

    public static func contrast(_ first: UInt32, _ second: UInt32) -> Double {
        func luminance(_ color: UInt32) -> Double {
            zip([16, 8, 0], [0.2126, 0.7152, 0.0722]).reduce(0.0) { sum, pair in
                let component = Double((color >> pair.0) & 255) / 255
                let linear = component <= 0.04045 ? component / 12.92 : pow((component + 0.055) / 1.055, 2.4)
                return sum + pair.1 * linear
            }
        }
        let a = luminance(first) + 0.05
        let b = luminance(second) + 0.05
        return max(a, b) / min(a, b)
    }
}
