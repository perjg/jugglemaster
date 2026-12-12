// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "JMKit",
    platforms: [.iOS(.v18), .tvOS(.v18), .macOS(.v15)],
    products: [
        .library(name: "JMKit", targets: ["JMKit"])
    ],
    targets: [
        // The apps' shared logic: src/jmlib/core (jm_core.h), linked here as Sources/JMCore
        .target(name: "JMCore"),
        .target(name: "JMKit", dependencies: ["JMCore"]),
        .testTarget(
            name: "JMKitTests",
            dependencies: ["JMKit"]
        ),
    ],
    cxxLanguageStandard: .cxx17
)
