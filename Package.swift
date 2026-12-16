// swift-tools-version:6.0
import PackageDescription

// Release manifest. Each release's tag points this at that release's archive and
// checksum (on a commit that sits on no branch), so depend on a version tag, not on
// a branch.
let package = Package(
    name: "Core-TGBDual",
    platforms: [.iOS(.v17), .tvOS(.v17), .macOS(.v14), .macCatalyst(.v17), .visionOS(.v1), .watchOS(.v9)],
    products: [.library(name: "libtgbdual", targets: ["libtgbdual"])],
    targets: [
        .binaryTarget(
            name: "libtgbdual",
            url: "https://github.com/Provenance-Emu/Core-TGBDual/releases/download/v0.1.1/libtgbdual.xcframework.zip",
            checksum: "86da51560f6eb2f034602370b716d915cdfc24803fa8e97934abaa9200c83813"
        )
    ]
)
