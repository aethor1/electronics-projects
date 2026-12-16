import Foundation

public enum Updates {
    public static func version(tag: String) -> Version? {
        guard tag.hasPrefix("mp3-v") else { return nil }
        return Version(String(tag.dropFirst(5)))
    }

    public static func hasAppUpdate(latest: Version?, installed: Version?) -> Bool {
        guard let latest, let installed else { return false }
        return latest > installed
    }

    public static func hasPlayerUpdate(latest: Version?, installed: Version?) -> Bool {
        guard let latest else { return false }
        return installed.map { latest > $0 } ?? true
    }

    public static func summary(latest: Version?, app: Version?, player: PlayerInfo?) -> String {
        guard let latest else { return "No updates have been published yet." }
        let appResult: String
        if let app {
            appResult = hasAppUpdate(latest: latest, installed: app)
                ? "Mac app update \(latest) is available." : "Mac app \(app) is up to date."
        } else {
            appResult = "Latest release is \(latest), but this app's version is unknown."
        }
        guard let player else { return appResult + " No readable player is connected to check." }
        if hasPlayerUpdate(latest: latest, installed: player.version) {
            return appResult + " Player update \(latest) is available."
        }
        return appResult + " The player is up to date."
    }

    public static func checkFailure(_ error: Error) -> String {
        if error is URLError { return "Could not check for updates. Check your internet connection and try again." }
        let failure = error as NSError
        guard failure.domain == "GitHub" else {
            return "Could not read the update list from GitHub. Try again later."
        }
        if failure.code == 403 || failure.code == 429 {
            return "GitHub refused the update check (\(failure.code)), often from too many checks. Try again in an hour."
        }
        return "GitHub could not answer the update check (\(failure.code)). Try again later."
    }
}
