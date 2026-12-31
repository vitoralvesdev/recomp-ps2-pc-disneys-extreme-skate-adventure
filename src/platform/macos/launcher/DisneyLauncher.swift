// macOS launcher: the counterpart of src/launcher (Win32), with the same pages, config.ini,
// retroachievements.ini and save folder. The model is here; the screens are in Views.swift.
//
// The .app carries only the port (Resources/source.tar.gz). Installing unpacks it under
// Application Support and runs scripts/mac/build.sh there, so nothing from the disc is ever distributed.
import AppKit
import SwiftUI
import UniformTypeIdentifiers

// RecompLauncher (recomplauncher.com) sets RECOMPLAUNCHER=1 for every game it starts, and RECOMPLAUNCHER_DATA
// (the recompdata folder inside the install) for a game that ships a recomplauncher.json. Everything then
// lives there, as on Windows. The same folders are read by src/platform/macos/support_paths.h.
let underRecompLauncher = ProcessInfo.processInfo.environment["RECOMPLAUNCHER"] == "1"
let recompData = ProcessInfo.processInfo.environment["RECOMPLAUNCHER_DATA"]
    .flatMap { $0.isEmpty ? nil : URL(fileURLWithPath: $0, isDirectory: true) }
let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
    .appendingPathComponent("HighSky")
let dataDir = recompData ?? support.appendingPathComponent("DisneySkate")
let userDir = recompData ?? support.appendingPathComponent("DisneysExtremeSkateAdventure")
let sourceDir = dataDir.appendingPathComponent(recompData == nil ? "source" : "game")
let logsDir = dataDir.appendingPathComponent("logs")
let configFile = dataDir.appendingPathComponent("launcher/config.ini")
let accountFile = userDir.appendingPathComponent("retroachievements.ini")
let savesDir = userDir.appendingPathComponent(recompData == nil ? "Saves/profile-1" : "saves/profile-1")
let runtimeFile = sourceDir.appendingPathComponent("runtime/DisneySkateRuntime")
let discFile = sourceDir.appendingPathComponent("original/extracted/SLUS_206.07")
let installedCommitFile = sourceDir.appendingPathComponent(".source-commit")
let bundledCommit = Bundle.main.url(forResource: "source-commit", withExtension: nil)
    .flatMap { try? String(contentsOf: $0, encoding: .utf8) }

let repository = "vitoralvesdev/recomp-ps2-pc-disneys-extreme-skate-adventure"
let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "0.0.0"

let languages = [("", "English (original)"), ("pt-BR", "Português (Brasil)"), ("fr", "Français"), ("es", "Español"),
                 ("ar", "العربية"), ("ja", "日本語"), ("zh-CN", "简体中文"), ("de", "Deutsch"), ("it", "Italiano"),
                 ("nl", "Nederlands"), ("pt-PT", "Português (Portugal)"), ("ca", "Català")]

/// A key=value file; keys this launcher does not know are kept.
struct IniFile {
    let url: URL
    var lines: [String] = []

    init(_ url: URL, section: String) {
        self.url = url
        lines = ((try? String(contentsOf: url, encoding: .utf8)) ?? "")
            .split(whereSeparator: \.isNewline).map(String.init)
        if lines.isEmpty { lines = ["[\(section)]"] }
    }

    private func index(_ key: String) -> Int? {
        lines.firstIndex { $0.split(separator: "=", maxSplits: 1).first?.trimmingCharacters(in: .whitespaces) == key }
    }

    subscript(key: String) -> String {
        get {
            guard let i = index(key), let equals = lines[i].firstIndex(of: "=") else { return "" }
            return lines[i][lines[i].index(after: equals)...].trimmingCharacters(in: .whitespaces)
        }
        set {
            if let i = index(key) { lines[i] = "\(key)=\(newValue)" } else { lines.append("\(key)=\(newValue)") }
        }
    }

    func save() throws {
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try (lines.joined(separator: "\n") + "\n").write(to: url, atomically: true, encoding: .utf8)
    }
}

/// Looks for SLUS_206.07 in the root directory of a 2048-bytes-per-sector ISO 9660 image.
func checkDisc(_ url: URL) -> String? {
    guard let file = try? FileHandle(forReadingFrom: url) else { return "Não foi possível abrir o arquivo." }
    defer { try? file.close() }
    func read(_ offset: UInt64, _ count: Int) -> [UInt8] {
        guard (try? file.seek(toOffset: offset)) != nil, let data = try? file.read(upToCount: count) else { return [] }
        return [UInt8](data)
    }
    func number(_ bytes: [UInt8], _ at: Int) -> Int { (0..<4).reduce(0) { $0 | Int(bytes[at + $1]) << (8 * $1) } }

    let volume = read(16 * 2048, 2048)
    guard volume.count == 2048, Array(volume[1..<6]) == Array("CD001".utf8) else {
        return "Este arquivo não é uma imagem ISO (se veio em .rar ou .7z, extraia antes)."
    }
    let size = number(volume, 166)
    let root = read(UInt64(number(volume, 158)) * 2048, min(size, 1 << 20))
    var at = 0
    while at + 33 < root.count {
        let length = Int(root[at])
        if length == 0 { at = (at / 2048 + 1) * 2048; continue }
        let end = min(at + 33 + Int(root[at + 32]), root.count)
        if String(decoding: root[(at + 33)..<end], as: UTF8.self).uppercased().hasPrefix("SLUS_206.07") { return nil }
        at += length
    }
    return "Esta ISO não é a edição americana do jogo (SLUS-20607)."
}

/// Ends a process and everything it started (bash, cmake, ninja and the compilers).
func killTree(_ pid: Int32) {
    let search = Process(), output = Pipe()
    search.executableURL = URL(fileURLWithPath: "/usr/bin/pgrep")
    search.arguments = ["-P", String(pid)]
    search.standardOutput = output
    if (try? search.run()) != nil {
        let data = output.fileHandleForReading.readDataToEndOfFile()
        search.waitUntilExit()
        for child in String(decoding: data, as: UTF8.self).split(separator: "\n") {
            if let id = Int32(child) { killTree(id) }
        }
    }
    kill(pid, SIGTERM)
}

enum Page: String, CaseIterable {
    case play = "JOGAR", updates = "ATUALIZAÇÕES", install = "INSTALAÇÃO", mods = "MODS",
         settings = "CONFIGURAÇÕES", logs = "LOGS"

    var icon: String {
        switch self {
        case .play: return "play.fill"
        case .updates: return "doc.text"
        case .install: return "arrow.down.circle"
        case .mods: return "puzzlepiece.extension"
        case .settings: return "gearshape"
        case .logs: return "terminal"
        }
    }
}

enum StepState { case pending, running, done, failed }

let installSteps = ["Ferramentas do disco", "Extrair o jogo e gerar o código", "Preparar o áudio",
                    "Compilar o jogo", "Verificar a instalação"]

@MainActor
final class Model: ObservableObject {
    @Published var page = Page.play
    @Published var windowMode = "windowed" { didSet { store("window_mode", windowMode) } }
    @Published var fpsLimit = "60" { didSet { store("fps_limit", fpsLimit) } }
    @Published var widescreen = true { didSet { store("widescreen", widescreen ? "1" : "0") } }
    @Published var gpu = true { didSet { store("renderer", gpu ? "gpu" : "software") } }
    @Published var renderScale = "1" {
        didSet {
            store("render_scale", renderScale)
            // The 4K preset also sets the frame limit and the aspect, as on Windows.
            if renderScale == "6" && !loading { fpsLimit = "60"; widescreen = true }
        }
    }
    @Published var hdTextures = true { didSet { store("textures", hdTextures ? "hd" : "original") } }
    @Published var language = "" { didSet { store("language", language) } }
    @Published var cjMod = false { didSet { setMod("cj", cjMod) } }
    @Published var danteMod = false { didSet { setMod("dante", danteMod) } }
    @Published var performanceReport = false { didSet { store("performance_report", performanceReport ? "1" : "0") } }
    @Published var diagnostics = false { didSet { store("hang_diagnostics", diagnostics ? "1" : "0") } }
    @Published var checkOnStart = true { didSet { store("check_updates", checkOnStart ? "1" : "0") } }
    @Published var closeOnPlay = false { didSet { store("close_on_play", closeOnPlay ? "1" : "0") } }
    @Published var lastDisc = "" { didSet { store("last_iso", lastDisc) } }

    @Published var account = ""
    @Published var hardcore = false {
        didSet { if !loading { saveAccount { $0["hardcore"] = hardcore ? "1" : "0" } } }
    }
    @Published var loginMessage = ""

    @Published var installed = false
    /// The game is there, but it was installed by another build of the app.
    @Published var outdated = false
    @Published var installing = false
    @Published var playing = false
    @Published var steps = [StepState](repeating: .pending, count: installSteps.count)
    @Published var installLog: [String] = []
    @Published var message = ""
    @Published var failed = false
    @Published var updateState = "não verificado"
    @Published var newVersion: String?

    private var loading = true
    private var installer: Process?
    private var cancelled = false

    var hasTools: Bool { FileManager.default.fileExists(atPath: "/Library/Developer/CommandLineTools/usr/bin/clang")
        || FileManager.default.fileExists(atPath: "/Applications/Xcode.app/Contents/Developer") }
    var hasBrew: Bool { FileManager.default.isExecutableFile(atPath: "/opt/homebrew/bin/brew") }
    /// Files of a mod that are not in the installed copy; the same ones the Windows package carries.
    func missingModFiles(_ id: String) -> [String] {
        ["models/\(id)/\(id).skin.ps2", "models/\(id)/\(id).tex.ps2", "models/\(id)/\(id).cas.ps2", "foto.bin",
         "musica/\(id).wav", "video/\(id).pss", "vozes/\(id)_bail01.wav", "vozes/\(id)_trick01.wav"]
            .filter { !FileManager.default.fileExists(atPath:
                sourceDir.appendingPathComponent("mods/disneys-extreme-skate-adventure-\(id)-skater/\($0)").path) }
    }
    var saveCount: Int {
        (FileManager.default.enumerator(at: savesDir, includingPropertiesForKeys: [.isRegularFileKey])?
            .compactMap { $0 as? URL }
            .filter { (try? $0.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true }
            .count) ?? 0
    }

    init() {
        let config = IniFile(configFile, section: "launcher")
        if !config["window_mode"].isEmpty { windowMode = config["window_mode"] }
        if !config["fps_limit"].isEmpty { fpsLimit = config["fps_limit"] }
        widescreen = config["widescreen"] != "0"
        language = config["language"]
        gpu = config["renderer"] != "software"
        if !config["render_scale"].isEmpty { renderScale = config["render_scale"] }
        hdTextures = config["textures"] != "original"
        cjMod = config["mods"].split(separator: ",").contains("cj")
        danteMod = config["mods"].split(separator: ",").contains("dante")
        performanceReport = config["performance_report"] == "1"
        diagnostics = config["hang_diagnostics"] == "1"
        checkOnStart = config["check_updates"] != "0"
        closeOnPlay = config["close_on_play"] == "1"
        lastDisc = config["last_iso"]
        let ra = IniFile(accountFile, section: "RetroAchievements")
        account = ra["token"].isEmpty ? "" : ra["username"]
        hardcore = ra["hardcore"] == "1"
        loading = false
        refresh()
        if !installed { page = .install }
        if checkOnStart { checkUpdates() }
    }

    func refresh() {
        let files = FileManager.default
        let complete = files.isExecutableFile(atPath: runtimeFile.path) && files.fileExists(atPath: discFile.path)
            && files.fileExists(atPath: sourceDir.appendingPathComponent("assets/native/audio/catalog.tsv").path)
        // Updating the app does not touch the installed copy (code and mods): it has to be installed again.
        outdated = complete && bundledCommit != nil
            && (try? String(contentsOf: installedCommitFile, encoding: .utf8)) != bundledCommit
        installed = complete && !outdated
    }

    private func store(_ key: String, _ value: String) {
        guard !loading else { return }
        var config = IniFile(configFile, section: "launcher")
        config[key] = value
        do { try config.save() } catch { show("Não foi possível salvar as configurações: \(error.localizedDescription)") }
    }

    /// config.ini keeps the enabled mods as a comma-separated list; the other entries are left alone.
    private func setMod(_ id: String, _ on: Bool) {
        var mods = IniFile(configFile, section: "launcher")["mods"].split(separator: ",").map(String.init)
            .filter { $0 != id }
        if on { mods.append(id) }
        store("mods", mods.joined(separator: ","))
    }

    func show(_ text: String, error: Bool = true) {
        message = text
        failed = error
    }

    // MARK: RetroAchievements

    private func saveAccount(_ change: (inout IniFile) -> Void) {
        var ra = IniFile(accountFile, section: "RetroAchievements")
        change(&ra)
        do {
            try ra.save()
            try FileManager.default.setAttributes([.posixPermissions: 0o600], ofItemAtPath: accountFile.path)
        } catch { loginMessage = "Não foi possível salvar a conta: \(error.localizedDescription)" }
    }

    /// The password is only sent to RetroAchievements; the file keeps the user name and the token.
    func login(user: String, password: String) {
        loginMessage = "Conectando..."
        var request = URLRequest(url: URL(string: "https://retroachievements.org/dorequest.php")!)
        request.httpMethod = "POST"
        request.setValue("application/x-www-form-urlencoded", forHTTPHeaderField: "Content-Type")
        request.setValue("DisneysExtremeSkateAdventurePort/\(version)", forHTTPHeaderField: "User-Agent")
        let safe = CharacterSet(charactersIn: "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~")
        let encode = { (text: String) in text.addingPercentEncoding(withAllowedCharacters: safe) ?? "" }
        request.httpBody = "r=login2&u=\(encode(user))&p=\(encode(password))".data(using: .utf8)
        URLSession.shared.dataTask(with: request) { data, _, _ in
            let json = data.flatMap { try? JSONSerialization.jsonObject(with: $0) } as? [String: Any]
            let name = json?["User"] as? String, token = json?["Token"] as? String
            let success = json?["Success"] as? Bool == true, code = json?["Code"] as? String
            let answered = json != nil
            Task { @MainActor in
                guard answered else { self.loginMessage = "Sem resposta da RetroAchievements."; return }
                guard success, let name, let token else {
                    self.loginMessage = code == "invalid_credentials"
                        ? "Usuário ou senha incorretos." : "A RetroAchievements recusou o login."
                    return
                }
                self.saveAccount { $0["username"] = name; $0["token"] = token; $0["hardcore"] = self.hardcore ? "1" : "0" }
                self.account = name
                self.loginMessage = ""
            }
        }.resume()
    }

    func logout() {
        saveAccount { $0["token"] = "" }
        account = ""
    }

    // MARK: install

    func chooseDisc() {
        let panel = NSOpenPanel()
        panel.title = "ISO do Disney's Extreme Skate Adventure"
        panel.allowedContentTypes = [UTType(filenameExtension: "iso") ?? .data]
        guard panel.runModal() == .OK, let iso = panel.url else { return }
        if let problem = checkDisc(iso) { show(problem); return }
        lastDisc = iso.path
        show("ISO conferida: SLUS-20607.", error: false)
    }

    func install() {
        guard !installing, !playing else { return }
        guard let archive = Bundle.main.url(forResource: "source", withExtension: "tar.gz") else {
            return show("O aplicativo está incompleto (sem source.tar.gz).")
        }
        let iso = URL(fileURLWithPath: lastDisc)
        if let problem = checkDisc(iso) { return show(problem) }
        guard hasTools, hasBrew else { return show("Instale antes as ferramentas listadas acima.") }
        do {
            try FileManager.default.createDirectory(at: sourceDir, withIntermediateDirectories: true)
            try FileManager.default.createDirectory(at: logsDir, withIntermediateDirectories: true)
        } catch { return show(error.localizedDescription) }
        installing = true
        cancelled = false
        installed = false
        installLog = []
        steps = [StepState](repeating: .pending, count: installSteps.count)
        steps[0] = .running
        show("Instalando. A primeira vez demora bastante.", error: false)
        let script = sourceDir.appendingPathComponent("scripts/mac/build.sh").path
        // Extraction and build share one process so that cancelling stops whichever is running.
        installer = run("/bin/bash", ["-c", "/usr/bin/tar -xzf \"$1\" -C \"$2\" && exec /bin/bash \"$3\" \"$4\"", "install",
                                      archive.path, sourceDir.path, script, iso.path],
                        log: logsDir.appendingPathComponent("install.log")) { code in self.finishInstall(code) }
    }

    func cancelInstall() {
        guard let installer, installer.isRunning else { return }
        cancelled = true
        killTree(installer.processIdentifier)
    }

    private func follow(_ text: String) {
        for line in text.split(whereSeparator: \.isNewline) {
            if line.hasPrefix("== "), let number = line.dropFirst(3).first?.wholeNumberValue,
               (1...installSteps.count).contains(number) {
                for i in 0..<(number - 1) { steps[i] = .done }
                steps[number - 1] = .running
            }
            installLog.append(String(line.prefix(200)))
        }
        if installLog.count > 200 { installLog.removeFirst(installLog.count - 200) }
    }

    private func finishInstall(_ code: Int32) {
        installing = false
        installer = nil
        if code == 0, let bundledCommit {
            try? bundledCommit.write(to: installedCommitFile, atomically: true, encoding: .utf8)
        }
        refresh()
        if code == 0 && installed {
            steps = steps.map { _ in .done }
            show("Instalação concluída.", error: false)
        } else {
            steps = steps.map { $0 == .running ? .failed : $0 }
            show(cancelled ? "Instalação cancelada."
                 : "A instalação parou (código \(code)). Veja logs/install.log e tente de novo.")
        }
    }

    func uninstall() {
        guard !installing, !playing else { return }
        let alert = NSAlert()
        alert.messageText = "Desinstalar o jogo?"
        alert.informativeText = "Apaga o jogo e os dados extraídos da ISO. Saves, configurações, conta e logs ficam."
        alert.addButton(withTitle: "Cancelar")
        alert.addButton(withTitle: "Desinstalar")
        guard alert.runModal() == .alertSecondButtonReturn else { return }
        do {
            try FileManager.default.removeItem(at: sourceDir)
            show("Jogo desinstalado.", error: false)
        } catch { show("Não foi possível desinstalar: \(error.localizedDescription)") }
        refresh()
    }

    // MARK: play

    func play() {
        guard installed, !playing, !installing else { return }
        try? FileManager.default.createDirectory(at: logsDir, withIntermediateDirectories: true)
        // The game writes straight to the file, so it keeps running if the launcher closes.
        let log = logsDir.appendingPathComponent("game-session.log")
        FileManager.default.createFile(atPath: log.path, contents: nil)
        let game = Process()
        game.executableURL = runtimeFile
        game.arguments = [discFile.path]
        game.currentDirectoryURL = sourceDir
        if let file = try? FileHandle(forWritingTo: log) {
            game.standardOutput = file
            game.standardError = file
        }
        game.terminationHandler = { finished in
            let code = finished.terminationStatus
            Task { @MainActor in
                self.playing = false
                self.show(code == 0 ? "Jogo fechado." : "O jogo fechou com o código \(code). Veja a página LOGS.",
                          error: code != 0)
            }
        }
        do { try game.run() } catch { return show(error.localizedDescription) }
        playing = true
        show("Jogo aberto.", error: false)
        if closeOnPlay { NSApp.terminate(nil) }
    }

    private func run(_ path: String, _ arguments: [String], log: URL, done: @escaping (Int32) -> Void) -> Process? {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: path)
        process.arguments = arguments
        var environment = ProcessInfo.processInfo.environment
        // Apps do not inherit the shell's PATH, and Homebrew lives outside the default one.
        environment["PATH"] = "/opt/homebrew/bin:/usr/local/bin:" + (environment["PATH"] ?? "/usr/bin:/bin")
        process.environment = environment

        FileManager.default.createFile(atPath: log.path, contents: nil)
        let file = try? FileHandle(forWritingTo: log)
        let pipe = Pipe()
        process.standardOutput = pipe
        process.standardError = pipe
        pipe.fileHandleForReading.readabilityHandler = { handle in
            let data = handle.availableData
            guard !data.isEmpty else { handle.readabilityHandler = nil; return }
            try? file?.write(contentsOf: data)
            let text = String(decoding: data, as: UTF8.self)
            Task { @MainActor in self.follow(text) }
        }
        process.terminationHandler = { finished in
            let code = finished.terminationStatus
            Task { @MainActor in done(code) }
        }
        do { try process.run() } catch {
            done(-1)
            return nil
        }
        return process
    }

    // MARK: folders and updates

    func open(_ directory: URL) {
        try? FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        NSWorkspace.shared.open(directory)
    }

    func checkUpdates() {
        // RecompLauncher installs every release itself.
        if underRecompLauncher { updateState = "atualizado pelo RecompLauncher"; return }
        updateState = "verificando..."
        var request = URLRequest(url: URL(string: "https://api.github.com/repos/\(repository)/releases/latest")!)
        request.setValue("DisneySkateLauncher", forHTTPHeaderField: "User-Agent")
        URLSession.shared.dataTask(with: request) { data, _, _ in
            let json = data.flatMap { try? JSONSerialization.jsonObject(with: $0) } as? [String: Any]
            let tag = json?["tag_name"] as? String
            Task { @MainActor in
                guard let tag else { self.updateState = "sem resposta do GitHub"; return }
                let newer = tag.compare(version, options: .numeric) == .orderedDescending
                self.newVersion = newer ? tag : nil
                self.updateState = newer ? "nova versão \(tag)" : "atualizado"
            }
        }.resume()
    }
}

/// Quitting stops an installation in progress; a running game is left open.
final class AppDelegate: NSObject, NSApplicationDelegate {
    var model: Model?
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { true }
    func applicationWillTerminate(_ notification: Notification) {
        MainActor.assumeIsolated { model?.cancelInstall() }
    }
}

struct DisneyLauncherApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var delegate
    @StateObject private var model = Model()

    var body: some Scene {
        Window("Disney's Extreme Skate Adventure", id: "main") {
            LauncherView(model: model).onAppear { delegate.model = model }
        }
        .windowResizability(.contentSize)
    }
}
