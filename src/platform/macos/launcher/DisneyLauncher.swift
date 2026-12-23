// macOS launcher: the counterpart of src/launcher (Win32). It installs from the player's disc image,
// writes the same config.ini and retroachievements.ini, and starts the game.
//
// The .app carries only the port's sources (Resources/source.tar.gz). Installing unpacks them under
// Application Support and runs scripts/mac/build.sh there, so nothing from the disc is ever distributed.
import AppKit
import SwiftUI
import UniformTypeIdentifiers

let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
    .appendingPathComponent("HighSky")
let dataDir = support.appendingPathComponent("DisneySkate")
let userDir = support.appendingPathComponent("DisneysExtremeSkateAdventure")
let sourceDir = dataDir.appendingPathComponent("source")
let logsDir = dataDir.appendingPathComponent("logs")
let configFile = dataDir.appendingPathComponent("launcher/config.ini")
let accountFile = userDir.appendingPathComponent("retroachievements.ini")
let savesDir = userDir.appendingPathComponent("Saves/profile-1")

let languages = [("", "English (original)"), ("pt-BR", "Português (Brasil)"), ("fr", "Français"), ("es", "Español"),
                 ("ar", "العربية"), ("ja", "日本語"), ("zh-CN", "简体中文"), ("de", "Deutsch"), ("it", "Italiano"),
                 ("nl", "Nederlands"), ("pt-PT", "Português (Portugal)"), ("ca", "Català")]

/// A key=value file; keys this launcher does not know are kept.
struct IniFile {
    let url: URL
    let section: String
    var lines: [String] = []

    init(_ url: URL, section: String) {
        self.url = url
        self.section = section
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

@MainActor
final class Model: ObservableObject {
    @Published var windowMode = "windowed" { didSet { store("window_mode", windowMode) } }
    @Published var fpsLimit = "60" { didSet { store("fps_limit", fpsLimit) } }
    @Published var widescreen = true { didSet { store("widescreen", widescreen ? "1" : "0") } }
    @Published var gpu = true { didSet { store("renderer", gpu ? "gpu" : "software") } }
    @Published var renderScale = "1" { didSet { store("render_scale", renderScale) } }
    @Published var hdTextures = true { didSet { store("textures", hdTextures ? "hd" : "original") } }
    @Published var language = "" { didSet { store("language", language) } }
    @Published var cjMod = false { didSet { store("mods", cjMod ? "cj" : "") } }
    @Published var performanceReport = false { didSet { store("performance_report", performanceReport ? "1" : "0") } }
    @Published var diagnostics = false { didSet { store("hang_diagnostics", diagnostics ? "1" : "0") } }

    @Published var account = ""
    @Published var hardcore = false {
        didSet { if !loading { saveAccount { $0["hardcore"] = hardcore ? "1" : "0" } } }
    }
    @Published var loginMessage = ""
    @Published var status = ""
    @Published var log = ""
    @Published var busy = false
    @Published var playing = false
    private var loading = true

    var installed: Bool {
        FileManager.default.isExecutableFile(atPath: sourceDir.appendingPathComponent("runtime/DisneySkateRuntime").path)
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
        performanceReport = config["performance_report"] == "1"
        diagnostics = config["hang_diagnostics"] == "1"
        let ra = IniFile(accountFile, section: "RetroAchievements")
        account = ra["token"].isEmpty ? "" : ra["username"]
        hardcore = ra["hardcore"] == "1"
        loading = false
        status = installed ? "Jogo instalado." : "Escolha a sua ISO para instalar."
    }

    private func store(_ key: String, _ value: String) {
        guard !loading else { return }
        var config = IniFile(configFile, section: "launcher")
        config[key] = value
        do { try config.save() } catch { status = "Não foi possível salvar as configurações: \(error.localizedDescription)" }
    }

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
        request.setValue("DisneysExtremeSkateAdventurePort/0.7.0", forHTTPHeaderField: "User-Agent")
        let safe = CharacterSet(charactersIn: "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~")
        let encode = { (text: String) in text.addingPercentEncoding(withAllowedCharacters: safe) ?? "" }
        request.httpBody = "r=login2&u=\(encode(user))&p=\(encode(password))".data(using: .utf8)
        URLSession.shared.dataTask(with: request) { data, _, _ in
            let json = data.flatMap { try? JSONSerialization.jsonObject(with: $0) } as? [String: Any]
            Task { @MainActor in
                guard let json else { self.loginMessage = "Sem resposta da RetroAchievements."; return }
                guard json["Success"] as? Bool == true, let name = json["User"] as? String,
                      let token = json["Token"] as? String else {
                    self.loginMessage = json["Code"] as? String == "invalid_credentials"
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

    func chooseDisc() {
        let panel = NSOpenPanel()
        panel.title = "ISO do Disney's Extreme Skate Adventure"
        panel.allowedContentTypes = [UTType(filenameExtension: "iso") ?? .data]
        guard panel.runModal() == .OK, let iso = panel.url else { return }
        install(iso)
    }

    private func install(_ iso: URL) {
        guard let archive = Bundle.main.url(forResource: "source", withExtension: "tar.gz") else {
            status = "O aplicativo está incompleto (sem source.tar.gz)."
            return
        }
        busy = true
        log = ""
        status = "Instalando. A primeira vez demora bastante."
        do { try FileManager.default.createDirectory(at: sourceDir, withIntermediateDirectories: true) } catch {
            status = error.localizedDescription
            busy = false
            return
        }
        run("/usr/bin/tar", ["-xzf", archive.path, "-C", sourceDir.path], logName: "install.log") { code in
            guard code == 0 else { self.finishInstall(code); return }
            self.run("/bin/bash", [sourceDir.appendingPathComponent("scripts/mac/build.sh").path, iso.path],
                     logName: "install.log") { self.finishInstall($0) }
        }
    }

    private func finishInstall(_ code: Int32) {
        busy = false
        status = code == 0 && installed ? "Jogo instalado." : "A instalação falhou (código \(code)). Veja o registro."
    }

    func play() {
        playing = true
        status = "Jogo aberto."
        run(sourceDir.appendingPathComponent("runtime/DisneySkateRuntime").path,
            [sourceDir.appendingPathComponent("original/extracted/SLUS_206.07").path], logName: "game-session.log") { code in
            self.playing = false
            self.status = code == 0 ? "Jogo fechado." : "O jogo fechou com o código \(code). Veja game-session.log."
        }
    }

    private func run(_ path: String, _ arguments: [String], logName: String, done: @escaping (Int32) -> Void) {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: path)
        process.arguments = arguments
        process.currentDirectoryURL = sourceDir
        var environment = ProcessInfo.processInfo.environment
        // Apps do not inherit the shell's PATH, and Homebrew lives outside the default one.
        environment["PATH"] = "/opt/homebrew/bin:/usr/local/bin:" + (environment["PATH"] ?? "/usr/bin:/bin")
        process.environment = environment

        try? FileManager.default.createDirectory(at: logsDir, withIntermediateDirectories: true)
        let logFile = logsDir.appendingPathComponent(logName)
        if !FileManager.default.fileExists(atPath: logFile.path) || logName == "game-session.log" {
            FileManager.default.createFile(atPath: logFile.path, contents: nil)
        }
        let file = try? FileHandle(forWritingTo: logFile)
        _ = try? file?.seekToEnd()

        let pipe = Pipe()
        process.standardOutput = pipe
        process.standardError = pipe
        pipe.fileHandleForReading.readabilityHandler = { handle in
            let data = handle.availableData
            guard !data.isEmpty else { handle.readabilityHandler = nil; return }
            try? file?.write(contentsOf: data)
            let text = String(decoding: data, as: UTF8.self)
            Task { @MainActor in self.log = String((self.log + text).suffix(20_000)) }
        }
        process.terminationHandler = { finished in
            Task { @MainActor in done(finished.terminationStatus) }
        }
        do { try process.run() } catch {
            status = error.localizedDescription
            done(-1)
        }
    }

    func open(_ directory: URL) {
        try? FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
        NSWorkspace.shared.open(directory)
    }
}

struct LauncherView: View {
    @StateObject private var model = Model()
    @State private var user = ""
    @State private var password = ""

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Button(model.playing ? "Jogando..." : "Jogar") { model.play() }
                    .keyboardShortcut(.defaultAction)
                    .disabled(!model.installed || model.busy || model.playing)
                Button(model.installed ? "Reinstalar da ISO..." : "Instalar da ISO...") { model.chooseDisc() }
                    .disabled(model.busy || model.playing)
                if model.busy { ProgressView().controlSize(.small) }
                Text(model.status).foregroundStyle(.secondary)
            }
            TabView {
                Form {
                    Picker("Janela", selection: $model.windowMode) {
                        Text("Janela").tag("windowed")
                        Text("Sem borda").tag("borderless")
                        Text("Tela cheia").tag("fullscreen")
                    }
                    Picker("Quadros por segundo", selection: $model.fpsLimit) {
                        Text("60").tag("60")
                        Text("30").tag("30")
                    }
                    Toggle("Tela larga 16:9", isOn: $model.widescreen)
                    Picker("Idioma", selection: $model.language) {
                        ForEach(languages, id: \.0) { Text($0.1).tag($0.0) }
                    }
                    Toggle("Relatório de desempenho no log", isOn: $model.performanceReport)
                    Toggle("Diagnóstico de travamentos", isOn: $model.diagnostics)
                    Toggle("Renderizador de GPU (Metal)", isOn: $model.gpu)
                    Picker("Resolução interna", selection: $model.renderScale) {
                        Text("1x (640 x 448)").tag("1")
                        Text("2x (1280 x 896)").tag("2")
                        Text("3x (1920 x 1344)").tag("3")
                    }
                    .disabled(!model.gpu)
                    Toggle("Texturas HD", isOn: $model.hdTextures).disabled(!model.gpu)
                }
                .padding()
                .tabItem { Text("Configurações") }

                Form {
                    if model.account.isEmpty {
                        TextField("Usuário", text: $user)
                        SecureField("Senha", text: $password)
                        Button("Entrar") { model.login(user: user, password: password); password = "" }
                            .disabled(user.isEmpty || password.isEmpty)
                    } else {
                        Text("Conectado como \(model.account)")
                        Button("Sair") { model.logout() }
                    }
                    Toggle("Modo hardcore", isOn: $model.hardcore)
                    if !model.loginMessage.isEmpty { Text(model.loginMessage).foregroundStyle(.red) }
                }
                .padding()
                .tabItem { Text("Conquistas") }

                Form {
                    Toggle("CJ (Carl Johnson)", isOn: $model.cjMod)
                    Text("Os arquivos do mod ficam em mods/disneys-extreme-skate-adventure-cj-skater (ver docs/mod-cj.md).")
                        .font(.footnote).foregroundStyle(.secondary)
                    Button("Abrir a pasta dos mods") { model.open(sourceDir.appendingPathComponent("mods")) }
                }
                .padding()
                .tabItem { Text("Mods") }

                VStack(alignment: .leading) {
                    HStack {
                        Button("Abrir saves") { model.open(savesDir) }
                        Button("Abrir logs") { model.open(logsDir) }
                    }
                    ScrollView {
                        Text(model.log).font(.system(.caption, design: .monospaced))
                            .frame(maxWidth: .infinity, alignment: .leading).textSelection(.enabled)
                    }
                }
                .padding()
                .tabItem { Text("Registro") }
            }
        }
        .padding()
        .frame(minWidth: 640, minHeight: 440)
    }
}

@main
struct DisneyLauncherApp: App {
    var body: some Scene {
        WindowGroup("Disney's Extreme Skate Adventure") { LauncherView() }
    }
}
