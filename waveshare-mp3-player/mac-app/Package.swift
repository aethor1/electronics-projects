// swift-tools-version:5.9
import PackageDescription

let package = Package(
    name: "SendToMP3",
    platforms: [.macOS(.v13)],
    products: [
        .library(name: "PlayerCore", targets: ["PlayerCore"]),
        .executable(name: "SendToMP3", targets: ["SendToMP3"])
    ],
    targets: [
        .target(name: "PlayerCore"),
        .executableTarget(
            name: "SendToMP3",
            dependencies: ["PlayerCore"],
            exclude: ["Resources", "Downloader.swift", "Tools.swift", "Library.swift", "PlayerConfig.swift", "PlayerLink.swift"]
        ),
        .testTarget(name: "PlayerCoreTests", dependencies: ["PlayerCore"]),
        .testTarget(name: "SendToMP3Tests", dependencies: ["SendToMP3"])
    ]
)
