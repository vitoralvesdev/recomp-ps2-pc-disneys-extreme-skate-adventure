// RecompLauncher (recomplauncher.com) runs this app's executable without a window, as declared in
// recomplauncher.json: the counterpart of --prepare and --play in src/launcher.
//
//   --prepare --game=<iso>   builds the game from the player's disc into recompdata. Prints
//                            "progress <0..1> <text>" lines, "wrong-input game <reason>" for a refused image,
//                            and the reason of a failure on the last line.
//   --play                   replaces this process with the built game; exit code 20 if there is none.
import AppKit

private let notInstalledCode: Int32 = 20 // also in recomplauncher.json "exit_codes"
private let installStateFile = dataDir.appendingPathComponent("launcher/install-state.ini")

@main
enum Entry {
    static func main() {
        let arguments = Array(CommandLine.arguments.dropFirst())
        if arguments.contains("--prepare") {
            let game = arguments.first { $0.hasPrefix("--game=") }.map { String($0.dropFirst(7)) }
            exit(prepare(iso: game ?? ""))
        }
        if arguments.contains("--play") { exit(play()) }
        DisneyLauncherApp.main()
    }
}

private func say(_ line: String) {
    FileHandle.standardOutput.write(Data((line + "\n").utf8))
}

/// The game built by this build of the app is there and complete.
private func isBuilt() -> Bool {
    let files = FileManager.default
    return files.isExecutableFile(atPath: runtimeFile.path) && files.fileExists(atPath: discFile.path)
        && files.fileExists(atPath: sourceDir.appendingPathComponent("assets/native/audio/catalog.tsv").path)
        && (bundledCommit == nil || (try? String(contentsOf: installedCommitFile, encoding: .utf8)) == bundledCommit)
}

/// What build.sh needs and only the player can install: nothing is installed from here, since a RecompLauncher
/// setup step writes only inside the game's own folders.
private func missingTools() -> String? {
    let files = FileManager.default
    if !files.fileExists(atPath: "/Library/Developer/CommandLineTools/usr/bin/clang")
        && !files.fileExists(atPath: "/Applications/Xcode.app/Contents/Developer") {
        return "Falta a ferramenta da Apple. No Terminal, rode: xcode-select --install"
    }
    if !files.isExecutableFile(atPath: "/opt/homebrew/bin/brew") {
        return "Falta o Homebrew. Instale por https://brew.sh e tente de novo."
    }
    let missing = ["cmake", "ninja", "pkg-config", "ffmpeg", "python3"]
        .filter { !files.fileExists(atPath: "/opt/homebrew/opt/\($0)") }
        .map { $0 == "python3" ? "python" : $0 }
    return missing.isEmpty ? nil : "Faltam pacotes. No Terminal, rode: brew install \(missing.joined(separator: " "))"
}

/// Progress of a build.sh line: "== N/5" starts a step, and ninja's "[done/total]" moves inside the game build.
private struct BuildProgress {
    private static let starts = [0.02, 0.06, 0.15, 0.25, 0.99]
    private var step = 1
    private var shown = -1

    mutating func line(_ text: String) -> String? {
        var value: Double?
        if text.hasPrefix("== "), let number = text.dropFirst(3).first?.wholeNumberValue,
           (1...installSteps.count).contains(number) {
            step = number
            value = Self.starts[number - 1]
            shown = -1
        } else if step == 4, text.hasPrefix("["), let end = text.firstIndex(of: "]") {
            let parts = text[text.index(after: text.startIndex)..<end].split(separator: "/")
            if parts.count == 2, let done = Double(parts[0]), let total = Double(parts[1]), total > 0 {
                value = Self.starts[3] + (Self.starts[4] - Self.starts[3]) * min(done / total, 1)
            }
        }
        guard let value, Int(value * 100) > shown else { return nil }
        shown = Int(value * 100)
        return "progress \(String(format: "%.2f", value)) \(installSteps[step - 1])"
    }
}

private func prepare(iso: String) -> Int32 {
    let files = FileManager.default
    if isBuilt() {
        writeInstallState()
        say("progress 1 Already built")
        return 0
    }
    if iso.isEmpty {
        say("ERRO: escolha a ISO americana de PlayStation 2 (SLUS_206.07).")
        return 1
    }
    if let problem = checkDisc(URL(fileURLWithPath: iso)) {
        say("wrong-input game \(problem)")
        return 2
    }
    if let problem = missingTools() {
        say("ERRO: \(problem)")
        return 1
    }
    guard let archive = Bundle.main.url(forResource: "source", withExtension: "tar.gz") else {
        say("ERRO: o aplicativo está incompleto (sem source.tar.gz).")
        return 1
    }
    do {
        try files.createDirectory(at: sourceDir, withIntermediateDirectories: true)
        try files.createDirectory(at: logsDir, withIntermediateDirectories: true)
        // CMake caches absolute paths: after the game folder is moved, the old build trees cannot be reused.
        let previous = (try? String(contentsOf: installStateFile, encoding: .utf8)) ?? ""
        if !previous.isEmpty && !previous.contains("source_dir=\(sourceDir.path)\n") {
            try? files.removeItem(at: sourceDir.appendingPathComponent("build"))
        }
        try? files.removeItem(at: installedCommitFile)
    } catch {
        say("ERRO: \(error.localizedDescription)")
        return 1
    }

    let log = logsDir.appendingPathComponent("install.log")
    files.createFile(atPath: log.path, contents: nil)
    let logFile = try? FileHandle(forWritingTo: log)

    let build = Process(), pipe = Pipe()
    build.executableURL = URL(fileURLWithPath: "/bin/bash")
    build.arguments = ["-c", "/usr/bin/tar -xzf \"$1\" -C \"$2\" && exec /bin/bash \"$3\" \"$4\"", "install",
                       archive.path, sourceDir.path,
                       sourceDir.appendingPathComponent("scripts/mac/build.sh").path, iso]
    var environment = ProcessInfo.processInfo.environment
    environment["PATH"] = "/opt/homebrew/bin:/usr/local/bin:" + (environment["PATH"] ?? "/usr/bin:/bin")
    environment["HOMEBREW_NO_AUTO_UPDATE"] = "1"
    build.environment = environment
    build.standardOutput = pipe
    build.standardError = pipe
    do { try build.run() } catch {
        say("ERRO: \(error.localizedDescription)")
        return 1
    }

    // "Close" in RecompLauncher must stop the compilers too. Installed after run(), so the build does not
    // inherit the ignored signal.
    signal(SIGTERM, SIG_IGN)
    let terminate = DispatchSource.makeSignalSource(signal: SIGTERM, queue: .global())
    terminate.setEventHandler {
        killTree(build.processIdentifier)
        exit(143)
    }
    terminate.resume()

    var progress = BuildProgress()
    var pending = Data()
    var lastLine = ""
    func emit(_ data: Data) {
        let line = String(decoding: data, as: UTF8.self)
        if let report = progress.line(line) { say(report) }
        if !line.isEmpty {
            lastLine = String(line.prefix(200))
            say("  " + lastLine)
        }
    }
    while true {
        let data = pipe.fileHandleForReading.availableData
        if data.isEmpty { break }
        try? logFile?.write(contentsOf: data)
        pending.append(data)
        while let newline = pending.firstIndex(of: 10) {
            emit(Data(pending[pending.startIndex..<newline]))
            pending = Data(pending[pending.index(after: newline)...])
        }
    }
    emit(pending)
    build.waitUntilExit()

    if build.terminationStatus == 0 {
        try? bundledCommit?.write(to: installedCommitFile, atomically: true, encoding: .utf8)
    }
    guard build.terminationStatus == 0, isBuilt() else {
        say("ERRO: a instalação parou (código \(build.terminationStatus)): \(lastLine) Veja logs/install.log.")
        return 1
    }
    writeInstallState()
    say("progress 1 Instalação concluída.")
    return 0
}

/// recomplauncher.json "prepare.done".
private func writeInstallState() {
    try? FileManager.default.createDirectory(at: installStateFile.deletingLastPathComponent(),
                                             withIntermediateDirectories: true)
    try? "[install]\nversion=\(version)\nsource_dir=\(sourceDir.path)\n"
        .write(to: installStateFile, atomically: true, encoding: .utf8)
}

/// exec keeps the process id and group RecompLauncher watches, so its "Close Game" and the exit code work.
private func play() -> Int32 {
    guard isBuilt() else {
        say("ERRO: o jogo ainda não foi instalado a partir da ISO.")
        return notInstalledCode
    }
    try? FileManager.default.createDirectory(at: logsDir, withIntermediateDirectories: true)
    let log = open(logsDir.appendingPathComponent("game-session.log").path, O_WRONLY | O_CREAT | O_TRUNC, 0o644)
    if log >= 0 {
        dup2(log, STDOUT_FILENO)
        dup2(log, STDERR_FILENO)
        close(log)
    }
    FileManager.default.changeCurrentDirectoryPath(sourceDir.path)
    let arguments = [runtimeFile.path, discFile.path]
    var argv: [UnsafeMutablePointer<CChar>?] = arguments.map { strdup($0) } + [nil]
    execv(runtimeFile.path, &argv)
    say("ERRO: não foi possível abrir o jogo (errno \(errno)).")
    return 1
}
