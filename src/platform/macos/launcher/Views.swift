// Screens of the macOS launcher, with the layout and colours of the Windows one (src/launcher/app.cpp).
import AppKit
import SwiftUI

private func color(_ rgb: UInt32) -> Color {
    Color(red: Double(rgb >> 16 & 255) / 255, green: Double(rgb >> 8 & 255) / 255, blue: Double(rgb & 255) / 255)
}

private let cardColor = color(0x111A2E), sidebarColor = color(0x0A1020), borderColor = color(0x26334F),
    textColor = color(0xF2F5FF), mutedColor = color(0x94A2C4), accent = color(0xFF8A1E),
    accentLight = color(0xFFB25A), success = color(0x45D483), danger = color(0xFF6B6B), playColor = color(0x34B85F)

private struct Card<Content: View>: View {
    let title: String
    @ViewBuilder let content: Content

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(title).font(.title3.bold()).foregroundStyle(textColor)
            content
        }
        .padding(18)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(cardColor.opacity(0.94), in: RoundedRectangle(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).stroke(borderColor))
    }
}

private struct Note: View {
    let text: String
    init(_ text: String) { self.text = text }
    var body: some View {
        Text(text).font(.callout).foregroundStyle(mutedColor).fixedSize(horizontal: false, vertical: true)
    }
}

struct LauncherView: View {
    @ObservedObject var model: Model
    private let cover = Bundle.main.url(forResource: "capa-jogo", withExtension: "png").flatMap(NSImage.init(contentsOf:))

    var body: some View {
        HStack(spacing: 0) {
            sidebar
            VStack(spacing: 10) {
                if !model.message.isEmpty {
                    Text(model.message).foregroundStyle(model.failed ? danger : success)
                        .padding(10).frame(maxWidth: .infinity, alignment: .leading)
                        .background(cardColor.opacity(0.95), in: RoundedRectangle(cornerRadius: 9))
                }
                page
            }
            .padding(20)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .top)
            .background {
                ZStack {
                    sidebarColor
                    if let cover { Image(nsImage: cover).resizable().scaledToFill().opacity(0.28) }
                }
                .clipped()
            }
        }
        .frame(width: 960, height: 640)
        .preferredColorScheme(.dark)
        .tint(accent)
    }

    private var sidebar: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack(spacing: 10) {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 58, height: 58)
                VStack(alignment: .leading, spacing: 0) {
                    Text("DISNEY'S").font(.caption.bold()).foregroundStyle(mutedColor)
                    Text("EXTREME").font(.title2.weight(.heavy)).foregroundStyle(accent)
                    Text("SKATE").font(.title2.weight(.heavy)).foregroundStyle(accentLight)
                    Text("ADVENTURE").font(.caption.bold()).foregroundStyle(color(0x5AA9FF))
                }
            }
            Text("Launcher v\(version)  ·  macOS").font(.caption.bold()).foregroundStyle(color(0xBFD6FF))
                .padding(.vertical, 12)
            ForEach(Page.allCases, id: \.self) { page in
                Button {
                    model.page = page
                    model.refresh()
                } label: {
                    HStack {
                        Label(page.rawValue, systemImage: page.icon).font(.body.bold())
                        Spacer()
                        if page == .updates && model.newVersion != nil {
                            Text("NOVA").font(.caption2.bold()).padding(.horizontal, 6)
                                .background(accent, in: Capsule()).foregroundStyle(.black)
                        }
                    }
                    .foregroundStyle(model.page == page ? accentLight : mutedColor)
                    .padding(.horizontal, 12).frame(height: 40).contentShape(Rectangle())
                    .background(model.page == page ? accent.opacity(0.14) : .clear, in: RoundedRectangle(cornerRadius: 9))
                }
                .buttonStyle(.plain)
            }
            Spacer()
            Text("Port de fãs para macOS, não oficial e sem vínculo com a Disney.")
                .font(.caption).foregroundStyle(mutedColor)
            Link("github.com/vitoralvesdev", destination: URL(string: "https://github.com/\(repository)")!)
                .font(.caption.bold())
        }
        .padding(18)
        .frame(width: 236)
        .background(sidebarColor)
    }

    @ViewBuilder private var page: some View {
        switch model.page {
        case .play: PlayPage(model: model)
        case .updates: UpdatesPage(model: model)
        case .install: InstallPage(model: model)
        case .mods: ModsPage(model: model)
        case .settings: SettingsPage(model: model)
        case .logs: LogsPage()
        }
    }
}

private struct PlayPage: View {
    @ObservedObject var model: Model
    @State private var user = ""
    @State private var password = ""

    var body: some View {
        VStack(spacing: 12) {
            Card(title: model.account.isEmpty ? "Conquistas" : "Conquistas ligadas") {
                if model.account.isEmpty {
                    Note("Opcional. Sem conta da RetroAchievements o jogo não registra conquistas.")
                    HStack {
                        TextField("Usuário", text: $user)
                        SecureField("Senha", text: $password).onSubmit(login)
                        Button("Entrar", action: login).disabled(user.isEmpty || password.isEmpty)
                    }
                } else {
                    HStack {
                        Note("RetroAchievements · \(model.account)")
                        Spacer()
                        Button("Sair") { model.logout() }
                    }
                }
                Toggle("Modo hardcore", isOn: $model.hardcore)
                if !model.loginMessage.isEmpty { Text(model.loginMessage).foregroundStyle(accentLight) }
            }
            Card(title: "Saves") {
                HStack {
                    Note(model.saveCount == 0 ? "Nenhum save ainda. Eles ficam guardados mesmo se o jogo for desinstalado."
                         : "\(model.saveCount) arquivo(s) de memory card guardados neste Mac.")
                    Spacer()
                    Button("Abrir saves") { model.open(savesDir) }
                }
            }
            Spacer()
            Card(title: model.installed ? "Pronto para jogar"
                 : model.outdated ? "Instalação desatualizada" : "Jogo não instalado") {
                HStack(spacing: 20) {
                    VStack(alignment: .leading, spacing: 8) {
                        Picker("Idioma", selection: $model.language) {
                            ForEach(languages, id: \.0) { Text($0.1).tag($0.0) }
                        }
                        Button("Vídeo: \(model.gpu ? "GPU" : "Software") · \(model.renderScale == "6" ? "4K" : model.renderScale + "x")  ›") { model.page = .settings }
                            .buttonStyle(.link)
                        Note("Mod do CJ: \(model.cjMod ? "ligado" : "desligado")")
                    }
                    .frame(width: 260, alignment: .leading)
                    Button {
                        model.installed ? model.play() : (model.page = .install)
                    } label: {
                        Text(model.playing ? "JOGANDO..." : model.installed ? "▶  JOGAR"
                             : model.outdated ? "ATUALIZAR" : "INSTALAR")
                            .font(.title.bold()).foregroundStyle(.white)
                            .frame(maxWidth: .infinity, minHeight: 60)
                            .background(model.playing ? borderColor : playColor, in: RoundedRectangle(cornerRadius: 12))
                    }
                    .buttonStyle(.plain)
                    .keyboardShortcut(.defaultAction)
                    .disabled(model.playing || model.installing)
                }
            }
        }
    }

    private func login() {
        guard !user.isEmpty, !password.isEmpty else { return }
        model.login(user: user, password: password)
        password = ""
    }
}

private struct InstallPage: View {
    @ObservedObject var model: Model

    private func requirement(_ ok: Bool, _ name: String, _ help: String) -> some View {
        HStack(alignment: .top) {
            Image(systemName: ok ? "checkmark.circle.fill" : "xmark.circle.fill").foregroundStyle(ok ? success : danger)
            Text(ok ? name : "\(name) — \(help)").foregroundStyle(textColor).textSelection(.enabled)
        }
    }

    var body: some View {
        VStack(spacing: 12) {
            Card(title: "Instalar o jogo") {
                Note("Selecione a imagem do disco de PlayStation 2 (edição americana). Os arquivos são extraídos e "
                     + "preparados apenas neste computador. Precisa de cerca de 20 GB livres.")
                requirement(model.hasTools, "Ferramentas de linha de comando da Apple", "no Terminal: xcode-select --install")
                requirement(model.hasBrew, "Homebrew", "instale em https://brew.sh")
                HStack {
                    Text(model.lastDisc.isEmpty ? "Nenhuma ISO escolhida" : model.lastDisc)
                        .lineLimit(1).truncationMode(.middle).foregroundStyle(mutedColor)
                    Spacer()
                    Button("Selecionar ISO") { model.chooseDisc() }.disabled(model.installing)
                }
                HStack {
                    Button(model.installed ? "Reinstalar" : model.outdated ? "Atualizar instalação" : "Instalar jogo") { model.install() }
                        .buttonStyle(.borderedProminent)
                        .disabled(model.installing || model.playing || model.lastDisc.isEmpty)
                    if model.installing { Button("Cancelar") { model.cancelInstall() } }
                    if (model.installed || model.outdated) && !model.installing {
                        if model.installed { Button("Jogar") { model.page = .play } }
                        Spacer()
                        Button("Desinstalar jogo", role: .destructive) { model.uninstall() }.disabled(model.playing)
                    }
                }
            }
            Card(title: "Etapas") {
                ForEach(installSteps.indices, id: \.self) { i in
                    HStack {
                        switch model.steps[i] {
                        case .pending: Image(systemName: "circle").foregroundStyle(mutedColor)
                        case .running: ProgressView().controlSize(.small).frame(width: 16, height: 16)
                        case .done: Image(systemName: "checkmark.circle.fill").foregroundStyle(success)
                        case .failed: Image(systemName: "xmark.circle.fill").foregroundStyle(danger)
                        }
                        Text(installSteps[i]).foregroundStyle(model.steps[i] == .pending ? mutedColor : textColor)
                    }
                }
                ProgressView(value: Double(model.steps.filter { $0 == .done }.count), total: Double(installSteps.count))
                Text(model.installLog.suffix(4).joined(separator: "\n"))
                    .font(.system(.caption, design: .monospaced)).foregroundStyle(mutedColor).lineLimit(4)
                    .frame(maxWidth: .infinity, minHeight: 56, alignment: .topLeading)
            }
        }
    }
}

private struct ModsPage: View {
    @ObservedObject var model: Model

    var body: some View {
        Card(title: "Mods") {
            Note("Os mods não alteram o jogo original nem a ISO: o runtime aplica o mod na memória ao abrir o jogo.")
            Toggle("CJ (Carl Johnson)", isOn: $model.cjMod).toggleStyle(.switch).font(.headline)
            Note("Adiciona o CJ como 15º skatista jogável, com corpo próprio sobre o esqueleto, as animações e os "
                 + "truques do Kid, cartão na roleta de seleção, vídeo e música próprios e vozes de queda e manobra.")
            if model.installed { status("cj") }
            Toggle("Dante (Devil May Cry)", isOn: $model.danteMod).toggleStyle(.switch).font(.headline)
            Note("Adiciona o Dante como skatista jogável, com corpo próprio sobre o esqueleto, as animações e os "
                 + "truques do Kid, cartão na roleta de seleção, música, vídeo e vozes próprios.")
            if model.installed {
                status("dante")
                Button("Abrir a pasta dos mods") { model.open(sourceDir.appendingPathComponent("mods")) }
            } else {
                Note("Os arquivos dos mods são copiados na instalação do jogo.")
            }
        }
    }

    private func status(_ id: String) -> some View {
        let missing = model.missingModFiles(id)
        return Text(missing.isEmpty ? "Arquivos do mod encontrados." : "Faltam arquivos: \(missing.joined(separator: ", "))")
            .foregroundStyle(missing.isEmpty ? success : danger)
    }
}

private struct SettingsPage: View {
    @ObservedObject var model: Model

    var body: some View {
        Card(title: "Configurações") {
            TabView {
                Form {
                    Picker("Modo de janela", selection: $model.windowMode) {
                        Text("Janela").tag("windowed")
                        Text("Sem borda").tag("borderless")
                        Text("Tela cheia").tag("fullscreen")
                    }
                    Picker("Quadros por segundo", selection: $model.fpsLimit) {
                        Text("60").tag("60")
                        Text("30").tag("30")
                    }
                    Toggle("Tela larga 16:9", isOn: $model.widescreen)
                    Toggle("Renderizador de GPU (Metal)", isOn: $model.gpu)
                    Picker("Resolução interna", selection: $model.renderScale) {
                        Text("1x (640 x 448)").tag("1")
                        Text("2x (1280 x 896)").tag("2")
                        Text("3x (1920 x 1344)").tag("3")
                        Text("4K/60").tag("6")
                    }
                    .disabled(!model.gpu)
                    Note("4K/60 usa 6x, 60 FPS e 16:9, mas o jogo não desenha acima do que o monitor mostra: na tela de um MacBook fica em 3x, com os filtros de texto do 4K.")
                    Toggle("Texturas HD", isOn: $model.hdTextures).disabled(!model.gpu)
                }
                .formStyle(.grouped)
                .tabItem { Text("Vídeo") }

                Form {
                    Picker("Idioma do jogo", selection: $model.language) {
                        ForEach(languages, id: \.0) { Text($0.1).tag($0.0) }
                    }
                    Note("Traduz menus, falas e metas; o que não foi traduzido fica em inglês.")
                }
                .formStyle(.grouped)
                .tabItem { Text("Idioma") }

                Form {
                    Toggle("Verificar atualizações ao abrir", isOn: $model.checkOnStart)
                    Toggle("Fechar o launcher ao abrir o jogo", isOn: $model.closeOnPlay)
                    Toggle("Relatório de desempenho no log", isOn: $model.performanceReport)
                    Toggle("Diagnóstico de travamentos (pesa no jogo)", isOn: $model.diagnostics)
                }
                .formStyle(.grouped)
                .tabItem { Text("Launcher") }

                Form {
                    LabeledContent("Saves") { Button("Abrir") { model.open(savesDir) } }
                    LabeledContent("Logs") { Button("Abrir") { model.open(logsDir) } }
                    LabeledContent("Jogo instalado") { Button("Abrir") { model.open(sourceDir) } }
                    LabeledContent("Teclado", value: "WASD/setas, Espaço/X, C, Enter, Tab, Q/E, Shift")
                    Button("Desinstalar jogo", role: .destructive) { model.uninstall() }
                        .disabled(!model.installed || model.playing || model.installing)
                    Note("Remove o jogo e os dados extraídos; saves, configurações e logs são mantidos.")
                }
                .formStyle(.grouped)
                .tabItem { Text("Pastas") }
            }
        }
    }
}

private struct LogsPage: View {
    @State private var name = "game-session.log"
    @State private var text = ""

    private func reload() {
        let url = logsDir.appendingPathComponent(name)
        guard let data = try? Data(contentsOf: url) else { text = "Ainda não há \(name)."; return }
        text = String(decoding: data.suffix(16_000), as: UTF8.self)
    }

    var body: some View {
        Card(title: "Logs") {
            HStack {
                Picker("", selection: $name) {
                    Text("Jogo").tag("game-session.log")
                    Text("Instalação").tag("install.log")
                }
                .pickerStyle(.segmented).frame(width: 220)
                Spacer()
                Button("Atualizar", action: reload)
                Button("Pasta") { NSWorkspace.shared.open(logsDir) }
                Button("Copiar") {
                    NSPasteboard.general.clearContents()
                    NSPasteboard.general.setString(text, forType: .string)
                }
            }
            ScrollView {
                Text(text).font(.system(.caption, design: .monospaced)).foregroundStyle(mutedColor)
                    .frame(maxWidth: .infinity, alignment: .leading).textSelection(.enabled)
            }
            .defaultScrollAnchor(.bottom)
        }
        .onAppear(perform: reload)
        .onChange(of: name) { reload() }
    }
}

private struct UpdatesPage: View {
    @ObservedObject var model: Model

    /// The "Histórico de versões" section of the release notes, as in the Windows launcher.
    private var history: [(String, String)] {
        guard let url = Bundle.main.url(forResource: "releases", withExtension: "md"),
              let notes = try? String(contentsOf: url, encoding: .utf8),
              let section = notes.range(of: "## Histórico de versões") else { return [] }
        return notes[section.upperBound...].components(separatedBy: "\n### ").dropFirst().map { entry in
            let lines = entry.split(separator: "\n").map(String.init)
            return (lines.first ?? "", lines.dropFirst().filter { $0.hasPrefix("- ") }.joined(separator: "\n"))
        }
    }

    var body: some View {
        Card(title: "Atualizações") {
            HStack {
                Note("v\(version)  ·  \(model.updateState)")
                Spacer()
                Button("Verificar novamente") { model.checkUpdates() }
                Link("Abrir página das versões", destination: URL(string: "https://github.com/\(repository)/releases")!)
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    ForEach(history, id: \.0) { title, items in
                        Text(title).font(.headline).foregroundStyle(accentLight)
                        Note(items)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
        }
    }
}
