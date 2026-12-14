import AppKit
import Foundation

func validateBundle(at url: URL) throws {
    let path = url.path
    func require(_ condition: Bool, _ message: String) throws {
        if !condition {
            throw NSError(domain: "Heist package check", code: 1,
                          userInfo: [NSLocalizedDescriptionKey: "\(path): \(message)"])
        }
    }

    try require(["vst3", "clap", "component"].contains(url.pathExtension),
                "expected a .vst3, .clap, or .component bundle")
    let infoURL = url.appendingPathComponent("Contents/Info.plist")
    let info = try PropertyListSerialization.propertyList(from: Data(contentsOf: infoURL), format: nil)
    let plist = info as? [String: Any]
    try require(plist?["CFBundlePackageType"] as? String == "BNDL", "expected CFBundlePackageType BNDL")
    let name = plist?["CFBundleExecutable"] as? String ?? ""
    try require(!name.isEmpty && name != "." && name != ".." && !name.contains("/"),
                "expected a valid CFBundleExecutable name")
    let executable = url.appendingPathComponent("Contents/MacOS").appendingPathComponent(name)
    let mode = try executable.resourceValues(forKeys: [.isRegularFileKey, .isExecutableKey])
    try require(mode.isRegularFile == true && mode.isExecutable == true,
                "Contents/MacOS/\(name) must be an executable regular file")
    let pkgInfo = try Data(contentsOf: url.appendingPathComponent("Contents/PkgInfo"))
    try require(pkgInfo.count == 8 && pkgInfo.prefix(4) == Data("BNDL".utf8),
                "expected an eight-byte BNDL PkgInfo")
    let metadata = try url.resourceValues(forKeys: [.isPackageKey])
    try require(metadata.isPackage == true && NSWorkspace.shared.isFilePackage(atPath: path),
                "macOS does not recognize this directory as a package")
    print("macOS package and executable verified for \(url.lastPathComponent)")
}

do {
    let paths = CommandLine.arguments.dropFirst()
    guard !paths.isEmpty else {
        fputs("Usage: swift tools/check_mac_bundles.swift BUNDLE...\n", stderr)
        exit(2)
    }
    for path in paths {
        try validateBundle(at: URL(fileURLWithPath: path, isDirectory: true))
    }
} catch {
    fputs("\(error.localizedDescription)\n", stderr)
    exit(1)
}
