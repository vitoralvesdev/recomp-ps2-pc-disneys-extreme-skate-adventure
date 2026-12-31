// Headless modes of the app's executable. RecompLauncher (recomplauncher.com) runs them as declared in
// recomplauncher.json, and the launcher window installs through --prepare too. The counterpart of --prepare and
// --play in src/launcher.
//
//   --prepare --game=<iso>   extracts the game data from the player's disc. Prints "progress <0..1> <text>"
//                            lines, "wrong-input game <reason>" for a refused image, and the reason of a failure
//                            on the last line.
//   --play                   replaces this process with the game; exit code 20 if the data is not there.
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

/// The data taken from the disc is complete. The game itself is in the app, so an update needs no new setup.
func hasGameData() -> Bool {
    FileManager.default.fileExists(atPath: discFile.path)
        && FileManager.default.fileExists(atPath: sourceDir.appendingPathComponent("assets/native/audio/catalog.tsv").path)
}

private func prepare(iso: String) -> Int32 {
    if hasGameData() {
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
    // Share of the whole setup taken by each step, and where it starts.
    let starts = [0.0, 0.45, 0.85], shares = [0.45, 0.40, 0.14]
    var shown = -1
    do {
        try FileManager.default.createDirectory(at: sourceDir, withIntermediateDirectories: true)
        try prepareDiscData(iso: URL(fileURLWithPath: iso), root: sourceDir, musicTool: musicTool) { step, fraction in
            let value = starts[step] + shares[step] * min(max(fraction, 0), 1)
            if Int(value * 100) > shown {
                shown = Int(value * 100)
                say("progress \(String(format: "%.2f", value)) \(installSteps[step])")
            }
        }
    } catch {
        say("ERRO: \(error.localizedDescription)")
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
    try? "[install]\nversion=\(version)\n".write(to: installStateFile, atomically: true, encoding: .utf8)
}

/// exec keeps the process id and group RecompLauncher watches, so its "Close Game" and the exit code work.
private func play() -> Int32 {
    guard hasGameData() else {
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
