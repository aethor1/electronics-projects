import SwiftUI

extension Color {
    static let grape = Color(red: 0.43, green: 0.23, blue: 0.86)
    static let punch = Color(red: 0.98, green: 0.29, blue: 0.48)
    static let mango = Color(red: 1, green: 0.69, blue: 0.2)
    static let lagoon = Color(red: 0.04, green: 0.72, blue: 0.66)
    static let midnight = Color(red: 0.14, green: 0.09, blue: 0.25)
}

extension Page {
    var color: Color {
        switch self {
        case .playlists: return .grape
        case .songs: return .punch
        case .youtube: return .red
        case .flashcards: return .lagoon
        case .player: return .indigo
        case .updates: return .blue
        }
    }
}

struct Equalizer: View {
    var body: some View {
        HStack(spacing: 3) {
            ForEach(0..<5) { index in
                Capsule()
                    .fill([Color.punch, .mango, .grape, .lagoon, .punch][index])
                    .frame(width: 4, height: [CGFloat(10), 20, 28, 17, 9][index])
            }
        }
        .accessibilityHidden(true)
    }
}

struct RecordArt: View {
    let color: Color

    var body: some View {
        Canvas { context, size in
            let unit = min(size.width, size.height) / 100
            context.translateBy(x: size.width / 2, y: size.height / 2)
            context.scaleBy(x: unit, y: unit)
            func circle(_ r: CGFloat) -> Path {
                Path(ellipseIn: CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r))
            }
            context.fill(circle(49), with: .color(.midnight))
            for radius in stride(from: CGFloat(24), through: 46, by: 3.5) {
                context.stroke(circle(radius), with: .color(.white.opacity(0.17)), lineWidth: 0.7)
            }
            for angle in [115.0, 295.0] {
                var shine = Path()
                shine.move(to: .zero)
                shine.addArc(center: .zero, radius: 48, startAngle: .degrees(angle),
                             endAngle: .degrees(angle + 28), clockwise: false)
                context.fill(shine, with: .color(.white.opacity(0.12)))
            }
            context.fill(circle(21), with: .color(color))
            context.stroke(circle(17), with: .color(.white.opacity(0.55)), lineWidth: 0.9)
            context.fill(circle(4), with: .color(.midnight))
        }
        .aspectRatio(1, contentMode: .fit)
        .accessibilityHidden(true)
    }
}

struct PageHeading: View {
    let page: Page
    @Environment(\.colorScheme) private var scheme

    var body: some View {
        HStack {
            Text(page.rawValue)
                .font(.system(size: 32, weight: .heavy, design: .rounded))
                .foregroundStyle(scheme == .dark ? Color.white : .midnight)
                .accessibilityAddTraits(.isHeader)
            Spacer()
            HStack(spacing: 14) {
                Image(systemName: "music.note").foregroundStyle(Color.punch).rotationEffect(.degrees(-18))
                Image(systemName: "sparkle").foregroundStyle(Color.mango).offset(y: -10)
                RecordArt(color: page == .songs ? .lagoon : .punch)
                    .frame(width: 88, height: 88)
                    .offset(y: 20)
                Image(systemName: "sparkle").foregroundStyle(Color.lagoon).offset(y: 6)
            }
            .font(.system(size: 21, weight: .bold))
            .frame(height: 64)
            .clipped()
            .accessibilityHidden(true)
        }
        .padding(.horizontal, 26)
        .padding(.top, 10)
        .background(
            LinearGradient(colors: [page.color.opacity(0.18), Color.punch.opacity(0.12), Color.mango.opacity(0.19)],
                           startPoint: .leading, endPoint: .trailing)
        )
    }
}

struct PrimaryAction: ButtonStyle {
    @Environment(\.isEnabled) private var enabled

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.system(.body, design: .rounded).weight(.bold))
            .foregroundStyle(.white)
            .padding(.horizontal, 15)
            .padding(.vertical, 7)
            .background(Color.grape, in: Capsule())
            .brightness(configuration.isPressed ? -0.12 : 0)
            .opacity(enabled ? 1 : 0.5)
            .contentShape(Capsule())
    }
}

enum MacAppearance: String, CaseIterable {
    case system = "Auto"
    case light = "Light"
    case dark = "Dark"

    var scheme: ColorScheme? {
        switch self {
        case .system: return nil
        case .light: return .light
        case .dark: return .dark
        }
    }
}

struct AppearancePicker: View {
    @AppStorage("macAppearance") private var appearance = MacAppearance.system

    var body: some View {
        Picker("Mac appearance", selection: $appearance) {
            ForEach(MacAppearance.allCases, id: \.self) { style in
                Text(style.rawValue).tag(style)
            }
        }
        .help("Auto follows the appearance of your Mac.")
    }
}
