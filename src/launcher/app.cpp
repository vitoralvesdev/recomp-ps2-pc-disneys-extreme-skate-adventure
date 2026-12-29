#include "app.h"

#include "config.h"
#include "install.h"
#include "languages.h"
#include "layout.h"
#include "log.h"
#include "package.h"
#include "child_process.h"
#include "resource.h"
#include "retroachievements.h"
#include "retroachievements_dialog.h"
#include "ui.h"
#include "update.h"
#include "version.h"

#include <commdlg.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shlobj.h>
#include <softpub.h>
#include <tlhelp32.h>
#include <WinTrust.h>
#include <windowsx.h>
#include <wintrust.h>

#pragma comment(lib, "wintrust.lib")

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <cwchar>
#include <deque>
#include <process.h>
#include <functional>
#include <iterator>
#include <sstream>
#include <thread>
#include <vector>

namespace ds {
namespace {

constexpr wchar_t kWindowClass[] = L"HighSkyDisneySkateLauncher";
constexpr wchar_t kWindowTitle[] = L"Disney's Extreme Skate Adventure";
constexpr UINT WM_APP_INSTALL_EVENT = WM_APP + 11;
constexpr UINT WM_APP_INSTALL_DONE = WM_APP + 12;
constexpr UINT WM_APP_GAME_EXITED = WM_APP + 13;
constexpr UINT WM_APP_UPDATE_DONE = WM_APP + 14;
constexpr UINT WM_APP_DOWNLOAD_PROGRESS = WM_APP + 15;
constexpr UINT WM_APP_DOWNLOAD_DONE = WM_APP + 16;
constexpr UINT WM_APP_STARTUP = WM_APP + 17;
constexpr UINT WM_APP_UNINSTALL_DONE = WM_APP + 18;
constexpr UINT WM_APP_GAME_WINDOW = WM_APP + 19;
constexpr UINT_PTR kUpdateSpinnerTimer = 1;

constexpr uint32_t kBgTop = 0x080D19;
constexpr uint32_t kBgBottom = 0x141C32;
constexpr uint32_t kCard = 0x111A2E;
constexpr uint32_t kCardSoft = 0x17213A;
constexpr uint32_t kField = 0x0B1324;
constexpr uint32_t kBorder = 0x26334F;
constexpr uint32_t kText = 0xF2F5FF;
constexpr uint32_t kMuted = 0x94A2C4;
constexpr uint32_t kFaint = 0x64739A;
constexpr uint32_t kAccent = 0xFF8A1E;
constexpr uint32_t kAccentLight = 0xFFB25A;
constexpr uint32_t kSuccess = 0x45D483;
constexpr uint32_t kWarning = 0xF2C14E;
constexpr uint32_t kDanger = 0xFF6B6B;
constexpr uint32_t kBlue = 0x5AA9FF;
constexpr uint32_t kSidebar = 0x0A1020;
constexpr uint32_t kPlay = 0x34B85F;
constexpr uint32_t kPlayLight = 0x63DC86;
constexpr uint32_t kPlayDark = 0x268F48;

// Logical (96 dpi) geometry of the frame: navigation sidebar, content margin and the
// bar with the play button at the bottom of the JOGAR page.
constexpr float kSidebarWidth = 236.0f;
constexpr float kContentMargin = 24.0f;
constexpr float kFooterHeight = 92.0f;
constexpr float kLogoSize = 56.0f;

using Gdiplus::RectF;

enum Page { PageHome, PageInstalling, PageReady, PageSettings, PageUpdates, PageLogs, PageMods };
enum NoticeKind { NoticeInfo, NoticeSuccess, NoticeWarning, NoticeError };
enum UpdateModalState { UpdateModalNone, UpdateModalChecking, UpdateModalNoUpdates };
enum SettingsTab { SettingsTabVideo, SettingsTabLanguage, SettingsTabLauncher, SettingsTabFolders,
                   SettingsTabCount };
enum NavIcon { NavIconPlay, NavIconNotes, NavIconInstall, NavIconSettings, NavIconLogs, NavIconMods };

enum Action {
    ActNone = 0,
    ActSelectIso,
    ActInstall,
    ActRefreshPackage,
    ActCancelInstall,
    ActRetryInstall,
    ActBackHome,
    ActPlay,
    ActBringGame,
    ActSettings,
    ActUpdates,
    ActLogs,
    ActMods,
    ActModOn,
    ActModOff,
    ActOpenGameFolder,
    ActBack,
    ActSaveSettings,
    ActCancelSettings,
    ActScale1,
    ActScale2,
    ActScale3,
    ActScale4k60,
    ActGpu,
    ActSoftware,
    ActVblankOn,
    ActVblankOff,
    ActWindowed,
    ActBorderless,
    ActFullscreen,
    ActFps30,
    ActFps60,
    ActWideOn,
    ActWideOff,
    ActTexturesOriginal,
    ActTexturesHd,
    ActDiagOn,
    ActDiagOff,
    ActPerfReportOn,
    ActPerfReportOff,
    ActUpdatesOn,
    ActUpdatesOff,
    ActLanguage,
    ActCheckUpdates,
    ActOpenRelease,
    ActDownloadInstaller,
    ActOpenSaves,
    ActOpenLogsFolder,
    ActOpenControls,
    ActRefreshLogs,
    ActCopyDiagnostics,
    ActUninstall,
    ActCloseUpdateModal,
    ActOpenHistoryRelease,
    ActNavPlay,
    ActNavInstall,
    ActOpenRepository,
    ActSettingsTab,
    ActLanguageMenu,
    ActCloseOnPlayOn,
    ActCloseOnPlayOff,
    ActRetroAchievements,
    ActClose,
};

// Rows the update page keeps in memory; the hit id encodes the row in four bits.
constexpr int kMaxHistoryReleases = 12;
constexpr int kHistoryTopicsPerRelease = 8;

struct HitTarget {
    RectF rect;
    int id = 0;
};

struct FontSet {
    std::unique_ptr<Gdiplus::Font> title;
    std::unique_ptr<Gdiplus::Font> heading;
    std::unique_ptr<Gdiplus::Font> subheading;
    std::unique_ptr<Gdiplus::Font> body;
    std::unique_ptr<Gdiplus::Font> bodyBold;
    std::unique_ptr<Gdiplus::Font> smallText;
    std::unique_ptr<Gdiplus::Font> smallBoldText;
    std::unique_ptr<Gdiplus::Font> button;
    std::unique_ptr<Gdiplus::Font> buttonSmall;
    std::unique_ptr<Gdiplus::Font> mono;
    std::unique_ptr<Gdiplus::Font> huge;
    std::unique_ptr<Gdiplus::Font> nav;
    std::unique_ptr<Gdiplus::Font> logo;
    std::unique_ptr<Gdiplus::Font> play;
};

struct UpdateOutcome {
    bool ok = false;
    std::wstring error;
    std::vector<ReleaseInfo> releases;
    bool hasUpdate = false;
    bool manual = false;
};

struct DownloadOutcome {
    bool ok = false;
    std::wstring error;
    fs::path path;
};

struct UninstallOutcome {
    bool ok = false;
    std::wstring error;
};

int hitId(int action, int value) { return action * 16 + value; }

// Mandatory integrity RID of this process (SECURITY_MANDATORY_*_RID), or 0 if
// the token cannot be read. A launcher started from a folder labeled Low (the
// Codex sandbox labels the repository that way) runs at 0x1000, where the shell
// refuses to open folders.
DWORD processIntegrityRid() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return 0;
    DWORD rid = 0;
    DWORD size = 0;
    GetTokenInformation(token, TokenIntegrityLevel, nullptr, 0, &size);
    std::vector<uint8_t> buffer(size);
    if (size != 0 &&
        GetTokenInformation(token, TokenIntegrityLevel, buffer.data(), size, &size)) {
        const auto* label = reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(buffer.data());
        const UCHAR count = *GetSidSubAuthorityCount(label->Label.Sid);
        if (count > 0) rid = *GetSidSubAuthority(label->Label.Sid, count - 1);
    }
    CloseHandle(token);
    return rid;
}

bool copyToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    bool copied = false;
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory) {
        void* destination = GlobalLock(memory);
        if (destination) {
            std::memcpy(destination, text.c_str(), bytes);
            GlobalUnlock(memory);
            copied = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        }
        if (!copied) GlobalFree(memory);
    }
    CloseClipboard();
    return copied;
}

std::wstring integrityName(DWORD rid) {
    if (rid == 0) return L"desconhecida";
    if (rid < SECURITY_MANDATORY_LOW_RID) return L"não confiável";
    if (rid < SECURITY_MANDATORY_MEDIUM_RID) return L"baixa";
    if (rid < SECURITY_MANDATORY_HIGH_RID) return L"média";
    return L"alta";
}

std::wstring firstLine(const std::wstring& text) {
    const size_t newline = text.find(L'\n');
    std::wstring line = newline == std::wstring::npos ? text : text.substr(0, newline);
    if (line.size() > 180) line = line.substr(0, 177) + L"...";
    return line;
}

bool hasAsciiOnly(const std::wstring& text) {
    for (wchar_t ch : text) {
        if (ch > 0x7f) return false;
    }
    return true;
}

bool verifyInstallerSignature(const fs::path& path, std::wstring& error) {
    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = path.c_str();

    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_DATA trustData{};
    trustData.cbStruct = sizeof(trustData);
    trustData.dwUIChoice = WTD_UI_NONE;
    trustData.fdwRevocationChecks = WTD_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
    trustData.dwUnionChoice = WTD_CHOICE_FILE;
    trustData.pFile = &fileInfo;
    trustData.dwStateAction = WTD_STATEACTION_VERIFY;

    const LONG status = WinVerifyTrust(nullptr, &action, &trustData);
    trustData.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &action, &trustData);
    if (status != S_OK) {
        error = L"O Windows não validou uma assinatura digital confiável para o instalador: " +
                windowsErrorMessage(static_cast<DWORD>(status));
        return false;
    }
    return true;
}

std::wstring relativeDisplayPath(const fs::path& path, const fs::path& base) {
    std::error_code ec;
    const fs::path relative = fs::relative(path, base, ec);
    if (!ec && !relative.empty()) {
        const std::wstring text = relative.wstring();
        if (text.rfind(L"..", 0) != 0) return text;
    }
    return path.wstring();
}

bool runtimeProcessRunning(const Layout& layout, std::wstring& error) {
    error.clear();
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        error = L"Não foi possível verificar os processos antes da desinstalação.";
        return true;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool running = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, L"DisneySkateRuntime.exe") != 0) continue;

            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
            if (!process) {
                error = L"Não foi possível verificar se o jogo está aberto. Feche-o e tente novamente.";
                running = true;
                break;
            }

            wchar_t processPath[32768]{};
            DWORD pathSize = static_cast<DWORD>(std::size(processPath));
            if (!QueryFullProcessImageNameW(process, 0, processPath, &pathSize)) {
                error = L"Não foi possível verificar se o jogo está aberto. Feche-o e tente novamente.";
                running = true;
            } else {
                std::error_code ec;
                const bool sameRuntime = fs::equivalent(fs::path(processPath), layout.runtimeExe(), ec);
                if ((!ec && sameRuntime) ||
                    (ec && _wcsicmp(processPath, layout.runtimeExe().wstring().c_str()) == 0)) {
                    running = true;
                }
            }
            CloseHandle(process);
            if (running) break;
        } while (Process32NextW(snapshot, &entry));
        if (!running && GetLastError() != ERROR_NO_MORE_FILES) {
            error = L"Não foi possível verificar os processos antes da desinstalação.";
            running = true;
        }
    } else {
        error = L"Não foi possível verificar os processos antes da desinstalação.";
        running = true;
    }
    CloseHandle(snapshot);
    return running;
}

std::wstring relativeDataArgument(const Layout& layout, const fs::path& executable) {
    std::error_code ec;
    const fs::path relative = fs::relative(executable, layout.dataRoot, ec);
    if (!ec && !relative.empty()) {
        const std::wstring generic = relative.generic_wstring();
        if (hasAsciiOnly(generic)) return generic;
    }
    return executable.wstring();
}

void applyGameEnvironment(const Layout& layout, const Settings& settings, bool diagnostics) {
    SetEnvironmentVariableW(L"DISNEY_RENDERER", settings.gpuRenderer ? L"gpu" : L"software");
    SetEnvironmentVariableW(L"DISNEY_NATIVE_VBLANK", settings.nativeVblank ? L"1" : L"0");
    // RecompLauncher's Big Picture mode is played from the couch: full screen, whatever the saved setting.
    wchar_t recompMode[16]{};
    GetEnvironmentVariableW(L"RECOMPLAUNCHER_MODE", recompMode, 16);
    SetEnvironmentVariableW(L"DISNEY_WINDOW_MODE",
                            windowModeEnvValue(wcscmp(recompMode, L"bigpicture") == 0 ? 2 : settings.windowMode));
    SetEnvironmentVariableW(L"DISNEY_FPS_LIMIT", std::to_wstring(settings.fpsLimit).c_str());
    SetEnvironmentVariableW(L"DISNEY_WIDESCREEN", settings.widescreen ? L"1" : L"0");
    // Texturas HD: o renderizador GPU filtra as texturas do jogo ao desenhar.
    SetEnvironmentVariableW(L"DISNEY_TEXTURES", settings.hdTextures ? L"1" : L"0");
    SetEnvironmentVariableW(L"PS2X_GS_HW_SCALE", std::to_wstring(settings.renderScale).c_str());
    SetEnvironmentVariableW(L"PS2X_GS_DIRECT_PRESENT", L"1");
    // O runtime lê a pasta languages e aplica o idioma escolhido (vazio = inglês original).
    SetEnvironmentVariableW(L"DISNEY_IDIOMAS_DIR",
                            languagesDirectory(layout.exeDir).wstring().c_str());
    // Mods ligados na aba Mods (ids separados por vírgula).
    SetEnvironmentVariableW(L"DISNEY_MODS_ATIVOS", settings.mods.empty() ? nullptr : settings.mods.c_str());
    // Arquivos do mod do CJ (mods\disneys-extreme-skate-adventure-cj-skater\models\cj\cj.*.ps2), gerados localmente; não fazem parte do repositório.
    SetEnvironmentVariableW(L"DISNEY_MOD_CJ_DIR", (layout.exeDir / L"mods" / L"disneys-extreme-skate-adventure-cj-skater").wstring().c_str());
    SetEnvironmentVariableW(L"DISNEY_MOD_DANTE_DIR", (layout.exeDir / L"mods" / L"disneys-extreme-skate-adventure-dante-skater").wstring().c_str());
    SetEnvironmentVariableW(L"DISNEY_MOD_COOP_DIR", (layout.exeDir / L"mods" / L"disneys-extreme-skate-adventure-players-co-op").wstring().c_str());
    SetEnvironmentVariableW(L"DISNEY_IDIOMA",
                            settings.language.empty() ? nullptr : settings.language.c_str());
    SetEnvironmentVariableW(L"DISNEY_SAVE_ROOT", layout.savesDir.wstring().c_str());
    // RetroAchievements: o runtime lê a conta conectada pelo launcher (usuário e token).
    SetEnvironmentVariableW(L"DISNEY_RA_CONFIG", ra::configPath().wstring().c_str());
    for (const wchar_t* name : {
             L"DISNEY_HANG_DIAGNOSTICS", L"DISNEY_HANG_OUTPUT", L"DISNEY_DIAG_MENU_INPUT",
             L"DISNEY_GPU_CAPTURE", L"DISNEY_GPU_VERIFY_SECONDS", L"DISNEY_AOT_TEST_FRAMES",
             L"DISNEY_PORT_DIAGNOSTICS", L"DISNEY_AOT_PROFILE", L"DISNEY_AOT_TRACE_VU",
             L"DISNEY_AOT_TRACE_CHAIN", L"DISNEY_AOT_TRACE_KICK", L"DISNEY_AOT_TRACE_PAD",
             L"DISNEY_AOT_HOST_CLOCK", L"PS2X_VU1_TRACE", L"PS2X_VU1_CAPTURE",
             // Ferramentas de desenvolvimento do runtime: nunca herdadas do ambiente do usuário, para o jogo
             // aberto pelo launcher não pagar por elas.
             L"DISNEY_FRAME_PACING", L"DISNEY_EE_PROFILE", L"DISNEY_SESSION_FRAMES", L"DISNEY_CAPTURE_INTERVAL",
             L"DISNEY_AUDIO_STATS_SECONDS", L"DISNEY_PRESENT_DEBUG", L"DISNEY_VU_CAPTURE", L"GOW_GS_HW_STATS",
             L"DISNEY_DIAG_INPUT"}) {
        SetEnvironmentVariableW(name, nullptr);
    }
    if (settings.hangDiagnostics || diagnostics) {
        std::error_code ec;
        const fs::path reports = layout.logsDir / L"hang-reports";
        fs::create_directories(reports, ec);
        SetEnvironmentVariableW(L"DISNEY_HANG_DIAGNOSTICS", L"1");
        SetEnvironmentVariableW(L"DISNEY_HANG_OUTPUT", reports.wstring().c_str());
    }
    // Só o que o usuário escolheu: o relatório de desempenho é leve e independente do diagnóstico de travamentos.
    if (settings.performanceReport) SetEnvironmentVariableW(L"DISNEY_FRAME_PACING", L"1");
}

struct ChildWindowTitle {
    DWORD processId = 0;
    bool changed = false;
};

BOOL CALLBACK setChildWindowTitle(HWND window, LPARAM data) {
    auto* child = reinterpret_cast<ChildWindowTitle*>(data);
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    if (processId != child->processId || !IsWindowVisible(window)) return TRUE;
    SetWindowTextW(window, kWindowTitle);
    child->changed = true;
    return FALSE;
}

void nameGameWindow(DWORD processId) {
    for (unsigned attempt = 0; attempt < 150; ++attempt) {
        ChildWindowTitle child{processId};
        EnumWindows(setChildWindowTitle, reinterpret_cast<LPARAM>(&child));
        if (child.changed) return;
        Sleep(100);
    }
}

// Starts the runtime with the player's settings, its output in game-session.log. Returns ERROR_SUCCESS and the
// open process handle, or the Windows error.
DWORD launchRuntime(const Layout& layout, const Settings& settings, bool diagnostics,
                    PROCESS_INFORMATION& process) {
    std::error_code ec;
    fs::create_directories(layout.gameLog().parent_path(), ec);

    applyGameEnvironment(layout, settings, diagnostics);

    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE log = CreateFileW(layout.gameLog().c_str(), GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, &security, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE) {
        log = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &security,
                          OPEN_EXISTING, 0, nullptr);
    }
    HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &security, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = log;
    startup.hStdError = log;
    startup.hStdInput = input;
    const std::wstring dataArgument = relativeDataArgument(layout, layout.gameElf());
    const std::wstring command =
        quoteExecutableCommand(layout.runtimeExe(), {dataArgument});
    logInfo(L"Iniciando jogo: " + command);
    const BOOL started =
        CreateProcessW(layout.runtimeExe().c_str(), const_cast<LPWSTR>(command.c_str()),
                       nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                       layout.dataRoot.wstring().c_str(), &startup, &process);
    const DWORD startError = started ? ERROR_SUCCESS : GetLastError();
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    return startError;
}

} // namespace

int playWithoutWindow(const Layout& layout) {
    std::wstring error;
    layout.ensureUserDirectories(error);
    Logger::instance().open(layout.launcherLog(), error);
    logInfo(L"Launcher " DISNEY_LAUNCHER_VERSION_STRING L" iniciado sem janela (--play)");
    logInfo(layout.describe());

    if (!inspectPackageForLaunch(layout).ready) {
        logError(L"O jogo ainda não foi instalado a partir da ISO.");
        return kPlayNotInstalled;
    }
    Config config;
    config.load(layout.configPath, error);

    PROCESS_INFORMATION process{};
    const DWORD startError =
        launchRuntime(layout, config.settings(), config.settings().hangDiagnostics, process);
    if (startError != ERROR_SUCCESS) {
        logError(L"Não foi possível abrir o jogo: " + windowsErrorMessage(startError));
        return 1;
    }
    CloseHandle(process.hThread);
    nameGameWindow(process.dwProcessId);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hProcess);
    // Closing the window can end the process with -1, which the launcher window also treats as a normal exit.
    return exitCode == 0xFFFFFFFFu ? 0 : static_cast<int>(exitCode);
}

class App::Impl {
public:
    Impl() = default;
    ~Impl();
    friend class App;

    bool initialize(HINSTANCE instance, bool diagnosticsMode);
    int run();

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

private:
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    bool createWindow();
    void createFonts();
    void loadLogoIcon();
    void createLogEdit();
    void destroyGraphics();

    void loadState();
    void loadCover();
    void loadLocalHistory();
    void setPage(int page);
    void setNotice(const std::wstring& text, NoticeKind kind);
    void setUpdateModal(UpdateModalState state);
    void refreshPackage();
    bool canInstall() const;
    bool validateSelectedIso();
    bool saveSettings();
    void applyDraft();
    bool draftChanged() const;
    std::wstring languageName(const std::wstring& code) const;

    void paint(HDC target);
    float contentTop() const { return notice_.empty() ? 24.0f : 72.0f; }
    float contentLeft() const { return kSidebarWidth + kContentMargin; }

    // Page painters receive the content column: left edge x and width w (logical units).
    void drawBackground(Gdiplus::Graphics& graphics, float width, float height);
    void drawSidebar(Gdiplus::Graphics& graphics, float height);
    void drawNavItem(Gdiplus::Graphics& graphics, float y, int icon, const std::wstring& label,
                     int action, bool active, bool enabled, bool badge);
    void drawNavIcon(Gdiplus::Graphics& graphics, int kind, const RectF& box,
                     const Gdiplus::Color& tint);
    void drawNotice(Gdiplus::Graphics& graphics, float x, float w);
    void drawNewsCard(Gdiplus::Graphics& graphics, float x, float y, float w);
    void drawPlayFooter(Gdiplus::Graphics& graphics, float x, float w, float height);
    void drawHome(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawInstalling(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawReady(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawSettings(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawUpdates(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawLogs(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawMods(Gdiplus::Graphics& graphics, float x, float w, float height, float top);
    void drawUpdateModal(Gdiplus::Graphics& graphics, float width, float height);

    void drawCard(Gdiplus::Graphics& graphics, const RectF& rect);
    void drawButton(Gdiplus::Graphics& graphics, const RectF& rect, const std::wstring& label,
                    int style, bool enabled, int action, int value = 0);
    void drawPill(Gdiplus::Graphics& graphics, const RectF& rect, const std::wstring& label,
                  bool selected, int action, int value);
    void drawStatusDot(Gdiplus::Graphics& graphics, float x, float y, const Gdiplus::Color& color);
    void drawChecklistRow(Gdiplus::Graphics& graphics, float x, float y, float width,
                          const std::wstring& label, const std::wstring& detail,
                          const Gdiplus::Color& color);
    void drawStepIcon(Gdiplus::Graphics& graphics, float x, float y, StepState state,
                      int index);
    int addHit(const RectF& rect, int action, int value, bool enabled);
    int hitTest(POINT point) const;

    void onAction(int action, int value);
    void onMouseMove(POINT point);
    void onMouseLeave();
    void onMouseDown(POINT point);
    void onMouseUp(POINT point);
    void scrollHistory(int delta);

    void startInstall();
    void cancelInstall();
    void startUninstall();
    void startGame();
    void bringGameToFront();
    void startUpdateCheck(bool manual);
    void startDownload();
    bool openPath(const fs::path& path);
    void openControls();
    void refreshLogEdit();
    void layoutLogEdit();
    void copyDiagnostics();
    std::wstring diagnosticsText() const;

    void handleInstallEvent(std::unique_ptr<InstallEvent> event);
    void handleInstallDone(std::unique_ptr<InstallResult> result);
    void handleUninstallDone(std::unique_ptr<UninstallOutcome> outcome);
    void handleUpdateDone(std::unique_ptr<UpdateOutcome> outcome);
    void handleDownloadDone(std::unique_ptr<DownloadOutcome> outcome);
    void handleGameExited(DWORD exitCode);

    float S(float value) const { return value * scale_; }
    RectF R(float x, float y, float w, float h) const {
        return RectF(S(x), S(y), S(w), S(h));
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND logEdit_ = nullptr;
    HFONT logEditFont_ = nullptr;
    HBRUSH logEditBrush_ = nullptr;
    bool diagnosticsMode_ = false;

    Layout layout_;
    Config config_;
    Settings settings_;
    Settings draft_;
    ra::Account raAccount_;
    PackageReport report_;
    int page_ = PageHome;
    int settingsTab_ = SettingsTabVideo;
    bool languageMenuOpen_ = false;

    std::wstring notice_;
    NoticeKind noticeKind_ = NoticeInfo;
    std::wstring isoPath_;
    bool isoValid_ = false;
    std::wstring isoStatus_;
    std::wstring isoDetail_;

    std::array<StepState, 5> stepStates_{};
    std::array<std::wstring, 5> stepMessages_{};
    int overallPercent_ = 0;
    bool installing_ = false;
    bool installFinished_ = false;
    bool installSucceeded_ = false;
    std::shared_ptr<CancelToken> installCancel_;
    std::thread installThread_;
    std::deque<std::wstring> installLog_;

    bool gameRunning_ = false;
    DWORD gamePid_ = 0;

    bool uninstalling_ = false;
    bool externalGameRunning_ = false;
    std::wstring runtimeCheckError_;
    std::thread uninstallThread_;

    bool updateChecking_ = false;
    bool updateHasNew_ = false;
    UpdateModalState updateModal_ = UpdateModalNone;
    int updateSpinnerAngle_ = 0;
    ReleaseInfo release_;
    std::vector<ReleaseInfo> history_;
    std::vector<std::vector<std::wstring>> historyTopics_;
    float historyScroll_ = 0.0f;
    float historyContent_ = 0.0f;
    float historyViewport_ = 0.0f;
    std::wstring updateStatus_;
    std::wstring updateError_;
    std::wstring downloadedInstaller_;
    bool downloading_ = false;
    int downloadPercent_ = 0;
    std::shared_ptr<CancelToken> downloadCancel_;

    std::unique_ptr<Gdiplus::Bitmap> cover_;
    IStream* coverStream_ = nullptr;
    HICON logoIcon_ = nullptr;
    FontSet fonts_;
    float scale_ = 1.0f;
    UINT dpi_ = 96;

    std::vector<HitTarget> hits_;
    int hoverId_ = 0;
    int pressedId_ = 0;
    bool trackingMouse_ = false;
    bool startupChecked_ = false;
    bool closing_ = false;
};

App::Impl::~Impl() {
    if (installCancel_) installCancel_->cancel();
    if (downloadCancel_) downloadCancel_->cancel();
    if (installThread_.joinable()) installThread_.join();
    if (uninstallThread_.joinable()) uninstallThread_.join();
    destroyGraphics();
    Logger::instance().close();
}

void App::Impl::destroyGraphics() {
    fonts_ = FontSet{};
    cover_.reset();
    if (coverStream_) {
        coverStream_->Release();
        coverStream_ = nullptr;
    }
    if (logoIcon_) {
        DestroyIcon(logoIcon_);
        logoIcon_ = nullptr;
    }
    if (logEditFont_) {
        DeleteObject(logEditFont_);
        logEditFont_ = nullptr;
    }
    if (logEditBrush_) {
        DeleteObject(logEditBrush_);
        logEditBrush_ = nullptr;
    }
}

bool App::Impl::initialize(HINSTANCE instance, bool diagnosticsMode) {
    instance_ = instance;
    diagnosticsMode_ = diagnosticsMode;
    ui::initialize();

    const fs::path exe = thisExecutablePath();
    if (exe.empty()) return false;
    layout_ = Layout::detect(exe);

    std::wstring error;
    if (!layout_.ensureUserDirectories(error)) {
        MessageBoxW(nullptr, (L"Não foi possível preparar os dados do usuário:\n" + error).c_str(),
                    kWindowTitle, MB_OK | MB_ICONERROR);
        ui::shutdown();
        return false;
    }
    if (!Logger::instance().open(layout_.launcherLog(), error)) {
        MessageBoxW(nullptr, error.c_str(), kWindowTitle, MB_OK | MB_ICONWARNING);
    }
    logInfo(L"Launcher " DISNEY_LAUNCHER_VERSION_STRING L" iniciado");
    logInfo(layout_.describe());
    {
        const DWORD rid = processIntegrityRid();
        wchar_t ridText[16]{};
        swprintf_s(ridText, L"0x%04lX", static_cast<unsigned long>(rid));
        const std::wstring line =
            L"Integridade do processo: " + integrityName(rid) + L" (" + ridText + L")";
        if (rid != 0 && rid < SECURITY_MANDATORY_MEDIUM_RID) {
            logWarning(line + L"; os botões Abrir de pastas serão bloqueados pelo Windows.");
        } else {
            logInfo(line);
        }
    }

    if (!config_.load(layout_.configPath, error)) {
        setNotice(L"Não foi possível ler as configurações: " + error, NoticeWarning);
    }
    settings_ = config_.settings();
    draft_ = settings_;
    isoPath_ = settings_.lastIsoPath;
    raAccount_ = ra::loadAccount(ra::configPath());
    logInfo(raAccount_.connected()
                ? L"RetroAchievements: conta conectada (" + raAccount_.username + L")."
                : std::wstring(L"RetroAchievements: nenhuma conta conectada."));

    report_ = inspectPackageForLaunch(layout_);
    page_ = report_.ready ? PageReady : PageHome;
    if (page_ == PageHome) {
        logInfo(L"Pacote incompleto; exibindo a tela de instalação.");
    }

    if (!createWindow()) {
        ui::shutdown();
        return false;
    }
    createFonts();
    loadLogoIcon();
    loadCover();
    loadLocalHistory();
    createLogEdit();
    layoutLogEdit();

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    PostMessageW(hwnd_, WM_APP_STARTUP, 0, 0);
    return true;
}

bool App::Impl::createWindow() {
    static bool registered = false;
    HICON icon = LoadIconW(instance_, MAKEINTRESOURCEW(IDI_APP));
    if (!registered) {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.style = CS_HREDRAW | CS_VREDRAW;
        windowClass.lpfnWndProc = &Impl::wndProc;
        windowClass.hInstance = instance_;
        windowClass.hIcon = icon;
        windowClass.hIconSm = icon;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hbrBackground = nullptr;
        windowClass.lpszClassName = kWindowClass;
        if (!RegisterClassExW(&windowClass)) return false;
        registered = true;
    }

    const HDC screen = GetDC(nullptr);
    dpi_ = static_cast<UINT>(GetDeviceCaps(screen, LOGPIXELSX));
    ReleaseDC(nullptr, screen);
    if (dpi_ == 0) dpi_ = 96;
    scale_ = static_cast<float>(dpi_) / 96.0f;

    RECT desired{0, 0, static_cast<LONG>(S(1120)), static_cast<LONG>(S(720))};
    AdjustWindowRectEx(&desired, WS_OVERLAPPEDWINDOW, FALSE, 0);
    const int width = desired.right - desired.left;
    const int height = desired.bottom - desired.top;

    hwnd_ = CreateWindowExW(0, kWindowClass, kWindowTitle, WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, width, height, nullptr, nullptr,
                            instance_, this);
    if (!hwnd_) return false;

    RECT windowRect{};
    GetWindowRect(hwnd_, &windowRect);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const int x = monitor.rcWork.left +
                  ((monitor.rcWork.right - monitor.rcWork.left) -
                   (windowRect.right - windowRect.left)) /
                      2;
    const int y = monitor.rcWork.top +
                  ((monitor.rcWork.bottom - monitor.rcWork.top) -
                   (windowRect.bottom - windowRect.top)) /
                      2;
    SetWindowPos(hwnd_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return true;
}

void App::Impl::createFonts() {
    const wchar_t* family = L"Segoe UI";
    auto size = [this](float value) { return value * scale_; };
    fonts_.title = ui::createFont(family, size(26), true);
    fonts_.heading = ui::createFont(family, size(21), true);
    fonts_.subheading = ui::createFont(family, size(16), true);
    fonts_.body = ui::createFont(family, size(13.5f), false);
    fonts_.bodyBold = ui::createFont(family, size(13.5f), true);
    fonts_.smallText = ui::createFont(family, size(11), false);
    fonts_.smallBoldText = ui::createFont(family, size(11), true);
    fonts_.button = ui::createFont(family, size(14), true);
    fonts_.buttonSmall = ui::createFont(family, size(12), true);
    fonts_.mono = ui::createFont(L"Consolas", size(10.5f), false);
    fonts_.huge = ui::createFont(family, size(38), true);
    fonts_.nav = ui::createFont(family, size(12.5f), true);
    fonts_.logo = ui::createFont(family, size(20), true);
    fonts_.play = ui::createFont(family, size(21), true);

    if (logEditFont_) DeleteObject(logEditFont_);
    logEditFont_ = CreateFontW(-static_cast<int>(size(11.5f)), 0, 0, 0, FW_NORMAL, FALSE, FALSE,
                               FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (logEdit_) SendMessageW(logEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(logEditFont_),
                               TRUE);
}

// The sidebar logo is the game art (logo.ico, 16 to 256 px); app.ico, the window icon, spells the name.
void App::Impl::loadLogoIcon() {
    if (logoIcon_) {
        DestroyIcon(logoIcon_);
        logoIcon_ = nullptr;
    }
    const int size = static_cast<int>(S(kLogoSize));
    logoIcon_ = static_cast<HICON>(LoadImageW(instance_, MAKEINTRESOURCEW(IDI_LOGO), IMAGE_ICON,
                                              size, size, LR_DEFAULTCOLOR));
}

void App::Impl::createLogEdit() {
    logEdit_ = CreateWindowExW(
        0, L"EDIT", L"", WS_CHILD | ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL,
        0, 0, 10, 10, hwnd_, nullptr, instance_, nullptr);
    if (logEdit_) {
        SendMessageW(logEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(logEditFont_), TRUE);
        ShowWindow(logEdit_, SW_HIDE);
    }
    logEditBrush_ = CreateSolidBrush(RGB(12, 18, 32));
}

// The update history is part of the launcher itself (docs/releases/<versão>.md embedded as
// IDR_RELEASE_NOTES); GitHub is only asked whether a newer version exists.
void App::Impl::loadLocalHistory() {
    history_.clear();
    historyTopics_.clear();
    HRSRC resource = FindResourceW(instance_, MAKEINTRESOURCEW(IDR_RELEASE_NOTES), RT_RCDATA);
    HGLOBAL loaded = resource ? LoadResource(instance_, resource) : nullptr;
    const char* data = loaded ? static_cast<const char*>(LockResource(loaded)) : nullptr;
    const DWORD size = resource ? SizeofResource(instance_, resource) : 0;
    if (!data || size == 0) {
        logWarning(L"O histórico de versões embutido no launcher não foi encontrado.");
        return;
    }
    localHistory(toWide(std::string_view(data, size)), history_, historyTopics_);
    logInfo(L"Histórico de versões embutido: " + std::to_wstring(history_.size()) + L" versões.");
}

void App::Impl::loadCover() {
    cover_ = ui::loadImageFromResource(instance_, IDR_COVER_IMAGE, &coverStream_);
    if (!cover_) {
        cover_ = ui::loadImageFromFile(layout_.exeDir / L"docs" / L"capa-jogo.png",
                                       &coverStream_);
    }
}

int App::Impl::run() {
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

LRESULT CALLBACK App::Impl::wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    Impl* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = reinterpret_cast<Impl*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    }
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    return self->handleMessage(message, wParam, lParam);
}

LRESULT App::Impl::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT paintStruct{};
        HDC dc = BeginPaint(hwnd_, &paintStruct);
        paint(dc);
        EndPaint(hwnd_, &paintStruct);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_TIMER:
        if (wParam == kUpdateSpinnerTimer && updateModal_ == UpdateModalChecking) {
            updateSpinnerAngle_ = (updateSpinnerAngle_ + 30) % 360;
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        return 0;
    case WM_SIZE:
        layoutLogEdit();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_DPICHANGED: {
        dpi_ = HIWORD(wParam);
        scale_ = static_cast<float>(dpi_) / 96.0f;
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd_, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        createFonts();
        loadLogoIcon();
        layoutLogEdit();
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize.x = static_cast<LONG>(S(1040));
        info->ptMinTrackSize.y = static_cast<LONG>(S(740));
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!trackingMouse_) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
            TrackMouseEvent(&track);
            trackingMouse_ = true;
        }
        onMouseMove({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        return 0;
    }
    case WM_MOUSELEAVE:
        trackingMouse_ = false;
        onMouseLeave();
        return 0;
    case WM_LBUTTONDOWN:
        onMouseDown({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        return 0;
    case WM_LBUTTONUP:
        onMouseUp({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
        return 0;
    case WM_MOUSEWHEEL:
        if (page_ == PageUpdates && updateModal_ == UpdateModalNone) {
            scrollHistory(GET_WHEEL_DELTA_WPARAM(wParam) < 0 ? 60 : -60);
            return 0;
        }
        break;
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT && hoverId_ != 0) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_KEYDOWN:
        if (updateModal_ != UpdateModalNone) {
            if (updateModal_ == UpdateModalNoUpdates &&
                (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
                onAction(ActCloseUpdateModal, 0);
            }
            return 0;
        }
        if (wParam == VK_RETURN) {
            if (page_ == PageHome && canInstall()) onAction(ActInstall, 0);
            else if (page_ == PageReady && !gameRunning_) onAction(ActPlay, 0);
            else if (page_ == PageSettings) onAction(ActSaveSettings, 0);
            else if (page_ == PageUpdates) onAction(ActCheckUpdates, 0);
        } else if (wParam == VK_ESCAPE && languageMenuOpen_) {
            languageMenuOpen_ = false;
            InvalidateRect(hwnd_, nullptr, FALSE);
        } else if (wParam == VK_ESCAPE) {
            if (page_ == PageSettings || page_ == PageUpdates || page_ == PageLogs || page_ == PageMods)
                onAction(ActBack, 0);
            else if (page_ == PageInstalling && installFinished_)
                onAction(ActBackHome, 0);
        } else if (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_PRIOR ||
                   wParam == VK_NEXT) {
            if (page_ == PageUpdates && updateModal_ == UpdateModalNone) {
                const bool down = wParam == VK_DOWN || wParam == VK_NEXT;
                const bool notch = wParam == VK_PRIOR || wParam == VK_NEXT;
                scrollHistory(down ? (notch ? 240 : 32) : (notch ? -240 : -32));
            }
        } else if (wParam == VK_F5) {
            if (page_ == PageLogs) refreshLogEdit();
            else refreshPackage();
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        if (reinterpret_cast<HWND>(lParam) == logEdit_) {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, RGB(208, 219, 241));
            SetBkColor(dc, RGB(12, 18, 32));
            return reinterpret_cast<LRESULT>(logEditBrush_);
        }
        break;
    case WM_APP_INSTALL_EVENT:
        handleInstallEvent(std::unique_ptr<InstallEvent>(
            reinterpret_cast<InstallEvent*>(lParam)));
        return 0;
    case WM_APP_INSTALL_DONE:
        handleInstallDone(std::unique_ptr<InstallResult>(
            reinterpret_cast<InstallResult*>(lParam)));
        return 0;
    case WM_APP_UNINSTALL_DONE:
        handleUninstallDone(std::unique_ptr<UninstallOutcome>(
            reinterpret_cast<UninstallOutcome*>(lParam)));
        return 0;
    case WM_APP_GAME_WINDOW:
        // Close only after the game window got its title (nameGameWindow runs in this
        // process). The game has its own environment and log handle and keeps running.
        if (settings_.closeLauncherOnPlay && gameRunning_ && !closing_) {
            logInfo(L"Fechando o launcher após abrir o jogo (close_on_play=1).");
            closing_ = true;
            DestroyWindow(hwnd_);
        }
        return 0;
    case WM_APP_GAME_EXITED:
        handleGameExited(static_cast<DWORD>(wParam));
        return 0;
    case WM_APP_UPDATE_DONE:
        handleUpdateDone(std::unique_ptr<UpdateOutcome>(reinterpret_cast<UpdateOutcome*>(lParam)));
        return 0;
    case WM_APP_DOWNLOAD_PROGRESS:
        downloadPercent_ = static_cast<int>(wParam);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return 0;
    case WM_APP_DOWNLOAD_DONE:
        handleDownloadDone(std::unique_ptr<DownloadOutcome>(
            reinterpret_cast<DownloadOutcome*>(lParam)));
        return 0;
    case WM_APP_STARTUP:
        if (!startupChecked_) {
            startupChecked_ = true;
            if (settings_.checkUpdatesOnStart) startUpdateCheck(false);
        }
        return 0;
    case WM_CLOSE:
        if (installing_ && !installFinished_) {
            MessageBoxW(hwnd_, L"A instalação está em andamento. Cancele antes de fechar.",
                        kWindowTitle, MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        if (uninstalling_) {
            MessageBoxW(hwnd_, L"A desinstalação está em andamento. Aguarde a conclusão.",
                        kWindowTitle, MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        if (downloadCancel_) downloadCancel_->cancel();
        if (gameRunning_) {
            if (MessageBoxW(hwnd_,
                            L"O jogo continuará aberto. Deseja fechar o launcher?",
                            kWindowTitle, MB_YESNO | MB_ICONQUESTION) != IDYES) {
                return 0;
            }
        }
        closing_ = true;
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        logInfo(L"Launcher encerrado.");
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

void App::Impl::paint(HDC target) {
    RECT client{};
    GetClientRect(hwnd_, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    HDC memory = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, width, height);
    if (!memory || !bitmap) {
        if (memory) DeleteDC(memory);
        if (bitmap) DeleteObject(bitmap);
        return;
    }
    HGDIOBJ previous = SelectObject(memory, bitmap);

    {
        Gdiplus::Graphics graphics(memory);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
        hits_.clear();

        const float logicalWidth = width / scale_;
        const float logicalHeight = height / scale_;
        drawBackground(graphics, logicalWidth, logicalHeight);
        const float top = contentTop();
        const float x = contentLeft();
        const float w = logicalWidth - x - kContentMargin;

        switch (page_) {
        case PageHome: drawHome(graphics, x, w, logicalHeight, top); break;
        case PageInstalling: drawInstalling(graphics, x, w, logicalHeight, top); break;
        case PageReady: drawReady(graphics, x, w, logicalHeight, top); break;
        case PageSettings: drawSettings(graphics, x, w, logicalHeight, top); break;
        case PageUpdates: drawUpdates(graphics, x, w, logicalHeight, top); break;
        case PageLogs: drawLogs(graphics, x, w, logicalHeight, top); break;
        case PageMods: drawMods(graphics, x, w, logicalHeight, top); break;
        default: break;
        }
        drawNotice(graphics, x, w);
        drawSidebar(graphics, logicalHeight);
        if (updateModal_ != UpdateModalNone) {
            drawUpdateModal(graphics, logicalWidth, logicalHeight);
        }
    }

    BitBlt(target, 0, 0, width, height, memory, 0, 0, SRCCOPY);
    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
}

void App::Impl::drawBackground(Gdiplus::Graphics& graphics, float width, float height) {
    RectF bounds(0, 0, width, height);
    Gdiplus::LinearGradientBrush gradient(bounds, ui::color(kBgTop), ui::color(kBgBottom),
                                          Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&gradient, bounds);
}

void App::Impl::drawNavIcon(Gdiplus::Graphics& graphics, int kind, const RectF& box,
                            const Gdiplus::Color& tint) {
    // Simple line icons drawn here, so the launcher ships no icon font or extra image.
    Gdiplus::Pen pen(tint, S(1.8f));
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::SolidBrush brush(tint);
    const float s = box.Width;
    auto P = [&](float fx, float fy) { return Gdiplus::PointF(box.X + fx * s, box.Y + fy * s); };
    switch (kind) {
    case NavIconPlay: {
        const Gdiplus::PointF triangle[] = {P(0.24f, 0.12f), P(0.86f, 0.5f), P(0.24f, 0.88f)};
        graphics.FillPolygon(&brush, triangle, 3);
        break;
    }
    case NavIconNotes: {
        Gdiplus::GraphicsPath path;
        path.AddRectangle(RectF(box.X + 0.18f * s, box.Y + 0.08f * s, 0.64f * s, 0.84f * s));
        graphics.DrawPath(&pen, &path);
        for (float fy : {0.32f, 0.5f, 0.68f}) graphics.DrawLine(&pen, P(0.34f, fy), P(0.66f, fy));
        break;
    }
    case NavIconInstall: {
        graphics.DrawLine(&pen, P(0.5f, 0.08f), P(0.5f, 0.62f));
        const Gdiplus::PointF head[] = {P(0.28f, 0.42f), P(0.5f, 0.64f), P(0.72f, 0.42f)};
        graphics.DrawLines(&pen, head, 3);
        const Gdiplus::PointF tray[] = {P(0.12f, 0.62f), P(0.12f, 0.9f), P(0.88f, 0.9f),
                                        P(0.88f, 0.62f)};
        graphics.DrawLines(&pen, tray, 4);
        break;
    }
    case NavIconSettings: {
        const float knobs[] = {0.34f, 0.68f, 0.46f};
        const float rows[] = {0.22f, 0.5f, 0.78f};
        for (int i = 0; i < 3; ++i) {
            graphics.DrawLine(&pen, P(0.1f, rows[i]), P(0.9f, rows[i]));
            graphics.FillEllipse(&brush, RectF(box.X + (knobs[i] - 0.1f) * s,
                                               box.Y + (rows[i] - 0.1f) * s, 0.2f * s, 0.2f * s));
        }
        break;
    }
    case NavIconMods: {
        // quatro quadrados, um deles deslocado: peças encaixáveis
        for (int i = 0; i < 4; ++i) {
            const float fx = (i % 2) ? 0.54f : 0.1f, fy = (i / 2) ? 0.54f : 0.1f;
            graphics.DrawRectangle(&pen, RectF(box.X + fx * s, box.Y + fy * s, 0.36f * s, 0.36f * s));
        }
        break;
    }
    case NavIconLogs: {
        Gdiplus::GraphicsPath path;
        path.AddRectangle(RectF(box.X + 0.06f * s, box.Y + 0.14f * s, 0.88f * s, 0.72f * s));
        graphics.DrawPath(&pen, &path);
        const Gdiplus::PointF prompt[] = {P(0.24f, 0.36f), P(0.4f, 0.5f), P(0.24f, 0.64f)};
        graphics.DrawLines(&pen, prompt, 3);
        graphics.DrawLine(&pen, P(0.5f, 0.66f), P(0.74f, 0.66f));
        break;
    }
    default:
        break;
    }
}

void App::Impl::drawNavItem(Gdiplus::Graphics& graphics, float y, int icon,
                            const std::wstring& label, int action, bool active, bool enabled,
                            bool badge) {
    const RectF rect = R(12, y, kSidebarWidth - 24, 44);
    // The active page is not a hit target: re-entering Configurações would discard the draft.
    const int id = addHit(rect, action, 0, enabled && !active);
    const bool hot = enabled && !active && hoverId_ == id;
    if (active) {
        ui::fillRoundRect(graphics, rect, S(8), ui::color(kAccent, 26));
        ui::fillRoundRect(graphics, R(12, y + 9, 4, 26), S(2), ui::color(kAccent));
    } else if (hot) {
        ui::fillRoundRect(graphics, rect, S(8), ui::color(0x18223A));
    }
    const Gdiplus::Color tint = !enabled ? ui::color(kFaint, 150)
                                : active ? ui::color(kAccentLight)
                                : hot    ? ui::color(0xE7EDFF)
                                         : ui::color(kMuted);
    drawNavIcon(graphics, icon, R(30, y + 12, 20, 20), tint);
    ui::drawText(graphics, label, fonts_.nav, active ? ui::color(kText) : tint,
                 R(62, y, kSidebarWidth - 62 - 34, 44), ui::TextAlign::Left, false, true, 0,
                 true);
    if (badge) {
        const RectF pill = R(kSidebarWidth - 20 - 40, y + 13, 40, 18);
        ui::fillRoundRect(graphics, pill, S(9), ui::color(kAccent));
        ui::drawText(graphics, L"NOVA", fonts_.smallBoldText, ui::color(0x1B1004), pill,
                     ui::TextAlign::Center, false, true, 0, true);
    } else if (active) {
        ui::fillEllipse(graphics, R(kSidebarWidth - 20 - 12, y + 18, 8, 8), ui::color(kAccent));
    }
}

void App::Impl::drawSidebar(Gdiplus::Graphics& graphics, float height) {
    Gdiplus::SolidBrush panel(ui::color(kSidebar));
    graphics.FillRectangle(&panel, R(0, 0, kSidebarWidth, height));
    Gdiplus::Pen edge(ui::color(kBorder, 170), 1.0f);
    graphics.DrawLine(&edge, S(kSidebarWidth) - 0.5f, 0.0f, S(kSidebarWidth) - 0.5f, S(height));

    // Logo: the launcher's own icon next to a stacked title.
    if (logoIcon_) {
        HDC dc = graphics.GetHDC();
        DrawIconEx(dc, static_cast<int>(S(20)), static_cast<int>(S(26)), logoIcon_,
                   static_cast<int>(S(kLogoSize)), static_cast<int>(S(kLogoSize)), 0, nullptr,
                   DI_NORMAL);
        graphics.ReleaseHDC(dc);
    }
    const float textX = 20 + kLogoSize + 12;
    const float textW = kSidebarWidth - textX - 12;
    ui::drawText(graphics, L"DISNEY'S", fonts_.smallBoldText, ui::color(kMuted),
                 R(textX, 24, textW, 15));
    ui::drawText(graphics, L"EXTREME", fonts_.logo, ui::color(kAccent), R(textX, 37, textW, 24));
    ui::drawText(graphics, L"SKATE", fonts_.logo, ui::color(kAccentLight),
                 R(textX, 58, textW, 24));
    ui::drawText(graphics, L"ADVENTURE", fonts_.smallBoldText, ui::color(kBlue),
                 R(textX, 82, textW, 15));

    const RectF version = R(20, 110, kSidebarWidth - 40, 24);
    ui::fillRoundRect(graphics, version, S(12), ui::color(kBlue, 18));
    ui::strokeRoundRect(graphics, version, S(12), ui::color(kBlue, 80));
    ui::drawText(graphics, L"Launcher v" DISNEY_LAUNCHER_VERSION_STRING L"  ·  Windows x64",
                 fonts_.smallBoldText, ui::color(0xBFD6FF), version, ui::TextAlign::Center,
                 false, true, 0, true);

    // While the install thread runs only its page stays reachable; uninstall blocks all.
    const bool locked = installing_ || uninstalling_;
    const bool installPage = page_ == PageHome || page_ == PageInstalling;
    float y = 160;
    drawNavItem(graphics, y, NavIconPlay, L"JOGAR", ActNavPlay, page_ == PageReady, !locked,
                false);
    y += 50;
    drawNavItem(graphics, y, NavIconNotes, L"ATUALIZAÇÕES", ActUpdates, page_ == PageUpdates,
                !locked, updateHasNew_);
    y += 50;
    drawNavItem(graphics, y, NavIconInstall, L"INSTALAÇÃO", ActNavInstall, installPage,
                !uninstalling_, false);
    y += 50;
    drawNavItem(graphics, y, NavIconMods, L"MODS", ActMods, page_ == PageMods, !locked, false);
    y += 50;
    drawNavItem(graphics, y, NavIconSettings, L"CONFIGURAÇÕES", ActSettings,
                page_ == PageSettings, !locked, false);
    y += 50;
    drawNavItem(graphics, y, NavIconLogs, L"LOGS", ActLogs, page_ == PageLogs, !locked, false);

    ui::drawText(graphics, L"Port de fãs para Windows, não oficial e sem vínculo com a Disney.",
                 fonts_.smallText, ui::color(kFaint), R(20, height - 82, kSidebarWidth - 40, 32),
                 ui::TextAlign::Left, true, true, 2);
    const RectF link = R(20, height - 44, kSidebarWidth - 40, 20);
    const int linkId = addHit(link, ActOpenRepository, 0, true);
    ui::drawText(graphics, L"github.com/" DISNEY_LAUNCHER_REPOSITORY_OWNER, fonts_.smallBoldText,
                 ui::color(hoverId_ == linkId ? kAccent : kAccentLight), link,
                 ui::TextAlign::Left, false, true, 0, true);
}

void App::Impl::drawNotice(Gdiplus::Graphics& graphics, float x, float w) {
    if (notice_.empty()) return;
    uint32_t accent = kBlue;
    if (noticeKind_ == NoticeSuccess) accent = kSuccess;
    else if (noticeKind_ == NoticeWarning) accent = kWarning;
    else if (noticeKind_ == NoticeError) accent = kDanger;
    const RectF rect = R(x, 20, w, 38);
    ui::fillRoundRect(graphics, rect, S(9), ui::color(kCard, 235));
    ui::fillRoundRect(graphics, rect, S(9), ui::color(accent, 22));
    ui::strokeRoundRect(graphics, rect, S(9), ui::color(accent, 90));
    ui::fillEllipse(graphics, R(x + 14, 34, 10, 10), ui::color(accent));
    ui::drawText(graphics, firstLine(notice_), *fonts_.smallText, ui::color(0xE8EEFF),
                 R(x + 32, 30, w - 46, 20));
}

void App::Impl::drawCard(Gdiplus::Graphics& graphics, const RectF& rect) {
    ui::fillRoundRect(graphics, rect, S(16), ui::color(kCard, 246));
    ui::strokeRoundRect(graphics, rect, S(16), ui::color(kBorder, 210));
}

int App::Impl::addHit(const RectF& rect, int action, int value, bool enabled) {
    const int id = hitId(action, value);
    if (enabled) hits_.push_back({rect, id});
    return id;
}

void App::Impl::drawButton(Gdiplus::Graphics& graphics, const RectF& rect,
                           const std::wstring& label, int style, bool enabled, int action,
                           int value) {
    const int id = addHit(rect, action, value, enabled);
    const bool hot = enabled && hoverId_ == id;
    const bool down = enabled && pressedId_ == id;

    Gdiplus::Color fill;
    Gdiplus::Color border;
    Gdiplus::Color text;
    if (style == 0) { // primary
        fill = enabled ? ui::color(down ? 0xE87512 : hot ? kAccentLight : kAccent)
                       : ui::color(0x352C25);
        border = enabled ? ui::color(down ? 0xC9640C : kAccentLight, 160) : ui::color(0x4A3A2C);
        text = enabled ? ui::color(0x1B1004) : ui::color(0x8C7A66);
    } else if (style == 1) { // secondary
        fill = ui::color(hot ? 0x223052 : kCardSoft);
        border = ui::color(hot ? 0x3A4D75 : kBorder);
        text = enabled ? ui::color(0xE7EDFF) : ui::color(kFaint);
    } else if (style == 2) { // danger
        fill = ui::color(enabled ? (hot ? 0x4A222C : 0x361A22) : 0x241C28);
        border = ui::color(enabled ? 0x7A3040 : 0x40303E);
        text = ui::color(enabled ? 0xFFB9C2 : kFaint);
    } else if (style == 4) { // play
        fill = enabled ? ui::color(kPlay) : ui::color(0x1C2E25);
        border = enabled ? ui::color(down ? kPlayDark : kPlayLight, 170) : ui::color(0x2C4436);
        text = enabled ? ui::color(0x062012) : ui::color(0x6F8F7A);
    } else { // ghost
        fill = ui::color(0, 0);
        border = ui::color(0, 0);
        text = enabled ? ui::color(kMuted) : ui::color(kFaint);
    }
    const float radius = style == 4 ? S(12) : S(10);
    if (fill.GetA() > 0) {
        if ((style == 0 || style == 4) && enabled) {
            const uint32_t topColor =
                style == 4 ? (hot ? 0x8BEDA6 : kPlayLight) : kAccentLight;
            const uint32_t bottomColor =
                style == 4 ? (down ? kPlayDark : kPlay) : (down ? 0xE87512 : kAccent);
            RectF gradientRect = rect;
            if (down) gradientRect.Offset(0, S(1));
            Gdiplus::LinearGradientBrush gradient(gradientRect, ui::color(topColor),
                                                  ui::color(bottomColor),
                                                  Gdiplus::LinearGradientModeVertical);
            Gdiplus::GraphicsPath path;
            const float r = std::min({radius, rect.Width / 2, rect.Height / 2});
            path.AddArc(rect.X, rect.Y, r * 2, r * 2, 180, 90);
            path.AddArc(rect.X + rect.Width - r * 2, rect.Y, r * 2, r * 2, 270, 90);
            path.AddArc(rect.X + rect.Width - r * 2, rect.Y + rect.Height - r * 2, r * 2, r * 2,
                        0, 90);
            path.AddArc(rect.X, rect.Y + rect.Height - r * 2, r * 2, r * 2, 90, 90);
            path.CloseFigure();
            graphics.FillPath(&gradient, &path);
        } else {
            ui::fillRoundRect(graphics, rect, radius, fill);
        }
    }
    if (border.GetA() > 0) ui::strokeRoundRect(graphics, rect, radius, border);
    ui::drawText(graphics, label, style == 4 ? fonts_.play : fonts_.button, text, rect,
                 ui::TextAlign::Center, false, true, 0, true);
}

void App::Impl::drawPill(Gdiplus::Graphics& graphics, const RectF& rect,
                         const std::wstring& label, bool selected, int action, int value) {
    const int id = addHit(rect, action, value, true);
    const bool hot = hoverId_ == id;
    if (selected) {
        ui::fillRoundRect(graphics, rect, S(8), ui::color(kAccent, 36));
        ui::strokeRoundRect(graphics, rect, S(8), ui::color(kAccent, 210));
    } else {
        ui::fillRoundRect(graphics, rect, S(8), ui::color(hot ? 0x1F2B47 : kCardSoft));
        ui::strokeRoundRect(graphics, rect, S(8), ui::color(kBorder));
    }
    ui::drawText(graphics, label, fonts_.buttonSmall,
                 ui::color(selected ? kAccentLight : hot ? 0xE7EDFF : kMuted), rect,
                 ui::TextAlign::Center, false, true, 0, true);
}

void App::Impl::drawStatusDot(Gdiplus::Graphics& graphics, float x, float y,
                              const Gdiplus::Color& dotColor) {
    ui::fillEllipse(graphics, R(x, y, 9, 9), dotColor);
}

void App::Impl::drawChecklistRow(Gdiplus::Graphics& graphics, float x, float y, float width,
                                 const std::wstring& label, const std::wstring& detail,
                                 const Gdiplus::Color& dotColor) {
    drawStatusDot(graphics, x, y + 4, dotColor);
    ui::drawText(graphics, label, fonts_.bodyBold, ui::color(0xE9EEFF),
                 R(x + 18, y - 2, width - 18, 20));
    ui::drawText(graphics, detail, *fonts_.smallText, ui::color(kMuted),
                 R(x + 18, y + 19, width - 18, 18));
}

void App::Impl::drawStepIcon(Gdiplus::Graphics& graphics, float x, float y, StepState state,
                             int index) {
    RectF circle = R(x, y, 24, 24);
    Gdiplus::Color fill = ui::color(0x1D2740);
    Gdiplus::Color border = ui::color(kBorder);
    Gdiplus::Color symbol = ui::color(kMuted);
    std::wstring glyph = std::to_wstring(index + 1);
    if (state == StepState::Running) {
        fill = ui::color(kAccent, 34);
        border = ui::color(kAccent, 200);
        symbol = ui::color(kAccentLight);
    } else if (state == StepState::Done) {
        fill = ui::color(kSuccess, 32);
        border = ui::color(kSuccess, 190);
        symbol = ui::color(kSuccess);
        glyph = L"\x2713";
    } else if (state == StepState::Warning) {
        fill = ui::color(kWarning, 32);
        border = ui::color(kWarning, 190);
        symbol = ui::color(kWarning);
        glyph = L"!";
    } else if (state == StepState::Failed) {
        fill = ui::color(kDanger, 32);
        border = ui::color(kDanger, 190);
        symbol = ui::color(kDanger);
        glyph = L"\x00d7";
    } else if (state == StepState::Skipped) {
        fill = ui::color(0x1A2438);
        border = ui::color(kBorder);
        symbol = ui::color(kFaint);
        glyph = L"\x2713";
    }
    ui::fillEllipse(graphics, circle, fill);
    Gdiplus::Pen pen(border, 1.0f);
    graphics.DrawEllipse(&pen, circle);
    ui::drawText(graphics, glyph, *fonts_.smallBoldText, symbol, circle, ui::TextAlign::Center,
                 false, true, 0, true);
}

void App::Impl::drawHome(Gdiplus::Graphics& graphics, float x, float w, float height, float top) {
    const float cardHeight = height - top - 24;
    const float gap = 18;
    const float leftWidth = (w - gap) * 0.6f;
    const float rightLeft = x + leftWidth + gap;
    const float rightWidth = w - leftWidth - gap;
    drawCard(graphics, R(x, top, leftWidth, cardHeight));
    drawCard(graphics, R(rightLeft, top, rightWidth, cardHeight));

    const float fieldX = x + 24;
    const float fieldW = leftWidth - 48;
    ui::drawText(graphics, L"Instalar o jogo", *fonts_.heading, ui::color(kText),
                 R(fieldX, top + 20, fieldW, 30));
    ui::drawText(graphics,
                 L"Selecione a imagem do disco de PlayStation 2 (edição americana). "
                 L"Os arquivos são extraídos e preparados apenas neste computador.",
                 *fonts_.body, ui::color(kMuted), R(fieldX, top + 58, fieldW, 48),
                 ui::TextAlign::Left, true);

    ui::drawText(graphics,
                 L"1  validar a ISO     2  extrair os dados     3  preparar os assets e o áudio",
                 *fonts_.smallText, ui::color(kFaint), R(fieldX, top + 112, fieldW, 20));

    const float fieldY = top + 146;
    const RectF field = R(fieldX, fieldY, fieldW, 52);
    ui::fillRoundRect(graphics, field, S(9), ui::color(kField));
    ui::strokeRoundRect(graphics, field, S(9), ui::color(isoValid_ ? kSuccess : kBorder, 190));
    ui::drawText(graphics, L"IMAGEM DO DISCO", *fonts_.smallBoldText, ui::color(kFaint),
                 R(fieldX + 14, fieldY + 7, fieldW - 170, 16));
    const std::wstring pathText =
        isoPath_.empty() ? L"Nenhuma imagem selecionada"
                         : fs::path(isoPath_).filename().wstring();
    ui::drawText(graphics, pathText, fonts_.body,
                 ui::color(isoPath_.empty() ? kFaint : 0xE9EEFF),
                 R(fieldX + 14, fieldY + 24, fieldW - 176, 20));
    drawButton(graphics, R(fieldX + fieldW - 154, fieldY + 9, 140, 34), L"Selecionar ISO",
               1, true, ActSelectIso);

    std::wstring status = isoStatus_;
    Gdiplus::Color statusColor = ui::color(kMuted);
    if (status.empty()) {
        status = report_.ready
                     ? L"O jogo já está instalado. Para reinstalar, desinstale em Configurações."
                     : L"A imagem será verificada antes de qualquer extração.";
    } else if (isoValid_) {
        statusColor = ui::color(kSuccess);
    } else {
        statusColor = ui::color(kDanger);
    }
    ui::drawText(graphics, status, *fonts_.smallText, statusColor,
                 R(fieldX, fieldY + 60, fieldW, 22));
    const float buttonY = top + cardHeight - 70;
    drawButton(graphics, R(fieldX, buttonY, 210, 46), L"Instalar jogo", 0,
               canInstall(), ActInstall);
    drawButton(graphics, R(fieldX + 222, buttonY, 160, 46), L"Verificar pacote", 1, true,
               ActRefreshPackage);

    ui::drawText(graphics, L"Saiba mais em docs\\launcher.md", *fonts_.smallText,
                 ui::color(kFaint), R(fieldX, buttonY + 50, fieldW, 16));

    // Component status -------------------------------------------------------
    const float rightX = rightLeft + 22;
    const float rightW = rightWidth - 44;
    ui::drawText(graphics, L"Componentes", *fonts_.subheading, ui::color(kText),
                 R(rightX, top + 20, rightW, 26));
    struct Row {
        const wchar_t* label;
    };
    static constexpr Row rows[] = {{L"Runtime do jogo"},
                                   {L"Dados originais"},
                                   {L"Módulos IOP"},
                                   {L"Assets nativos"},
                                   {L"Catálogo de áudio"}};
    float y = top + 62;
    for (const Row& row : rows) {
        const CheckItem* item = report_.find(row.label);
        std::wstring detail = item ? item->detail : L"não verificado";
        Gdiplus::Color dotColor = ui::color(kFaint);
        if (item) {
            if (item->status == CheckStatus::Ok) dotColor = ui::color(kSuccess);
            else if (item->status == CheckStatus::Warning) dotColor = ui::color(kWarning);
            else dotColor = ui::color(kDanger);
        }
        drawChecklistRow(graphics, rightX, y, rightW, row.label, detail, dotColor);
        y += 60;
    }
    drawButton(graphics, R(rightX, top + cardHeight - 58, rightW, 38), L"Verificar novamente",
               1, true, ActRefreshPackage);
}

void App::Impl::drawInstalling(Gdiplus::Graphics& graphics, float left, float width,
                               float height, float top) {
    const float cardHeight = height - top - 24;
    const RectF card = R(left, top, width, cardHeight);
    drawCard(graphics, card);
    const float x = left + 26;
    const float w = width - 52;

    ui::drawText(graphics, L"Preparando o jogo", *fonts_.heading, ui::color(kText),
                 R(x, top + 20, w - 120, 30));
    const std::wstring percentText = std::to_wstring(overallPercent_) + L"%";
    ui::drawText(graphics, percentText, fonts_.huge,
                 ui::color(installFinished_ && !installSucceeded_ ? kDanger : kAccentLight),
                 R(x, top + 10, w, 44), ui::TextAlign::Right);

    std::wstring status;
    for (int i = 0; i < 5; ++i) {
        if (stepStates_[i] == StepState::Running) status = stepMessages_[i];
    }
    if (status.empty()) {
        if (installFinished_ && installSucceeded_) status = L"Instalação concluída.";
        else if (installFinished_) status = L"A instalação parou. Veja os detalhes abaixo.";
        else status = L"Preparando os arquivos...";
    }
    ui::drawText(graphics, status, fonts_.body, ui::color(kMuted),
                 R(x, top + 56, w, 22), ui::TextAlign::Left, false, true);

    const float barY = top + 84;
    const RectF bar = R(x, barY, w, 10);
    ui::fillRoundRect(graphics, bar, S(5), ui::color(0x1B2640));
    if (overallPercent_ > 0) {
        RectF fill = bar;
        fill.Width = bar.Width * std::clamp(overallPercent_, 0, 100) / 100.0f;
        Gdiplus::Color fillColor = ui::color(kAccent);
        if (installFinished_ && installSucceeded_) fillColor = ui::color(kSuccess);
        else if (installFinished_) fillColor = ui::color(kDanger);
        if (fill.Width > S(2)) ui::fillRoundRect(graphics, fill, S(5), fillColor);
    }

    float stepY = top + 112;
    for (int i = 0; i < 5; ++i) {
        drawStepIcon(graphics, x, stepY, stepStates_[i], i);
        ui::drawText(graphics, installStepName(static_cast<InstallStep>(i)), fonts_.bodyBold,
                     ui::color(stepStates_[i] == StepState::Pending ? kMuted : 0xE9EEFF),
                     R(x + 36, stepY - 1, w - 36, 19));
        ui::drawText(graphics, stepMessages_[i], *fonts_.smallText, ui::color(kMuted),
                     R(x + 36, stepY + 19, w - 36, 17));
        stepY += 46;
    }

    const float buttonsY = top + cardHeight - 60;
    const float logY = buttonsY - 108;
    const RectF logRect = R(x, logY, w, 92);
    ui::fillRoundRect(graphics, logRect, S(9), ui::color(0x0B1220));
    ui::strokeRoundRect(graphics, logRect, S(9), ui::color(kBorder, 170));
    float lineY = logY + 9;
    const int firstLine = static_cast<int>(installLog_.size()) -
                          std::min<size_t>(installLog_.size(), 5);
    for (size_t i = static_cast<size_t>(std::max(0, firstLine)); i < installLog_.size(); ++i) {
        ui::drawText(graphics, installLog_[i], fonts_.mono, ui::color(0x9FB0D6),
                     R(x + 12, lineY, w - 24, 15));
        lineY += 15;
    }
    if (installLog_.empty()) {
        ui::drawText(graphics, L"Os detalhes da preparação aparecem aqui e em logs\\preparation.",
                     fonts_.mono, ui::color(kFaint), R(x + 12, lineY, w - 24, 15));
    }

    if (!installFinished_) {
        drawButton(graphics, R(x + w - 160, buttonsY, 160, 42), L"Cancelar", 2, true,
                   ActCancelInstall);
    } else {
        drawButton(graphics, R(x + w - 160, buttonsY, 160, 42), L"Voltar", 1, true,
                   ActBackHome);
        if (!installSucceeded_) {
            drawButton(graphics, R(x + w - 336, buttonsY, 160, 42), L"Tentar novamente", 0,
                       canInstall(), ActRetryInstall);
        } else {
            drawButton(graphics, R(x + w - 336, buttonsY, 160, 42), L"Jogar", 0,
                       report_.ready && !gameRunning_, ActPlay);
        }
    }
}

void App::Impl::drawNewsCard(Gdiplus::Graphics& graphics, float x, float y, float w) {
    static const std::vector<std::wstring> noTopics;
    const float h = 172;
    const RectF card = R(x, y, w, h);
    ui::fillRoundRect(graphics, card, S(14), ui::color(kCard, 228));
    ui::strokeRoundRect(graphics, card, S(14), ui::color(kBorder, 210));

    const bool fresh = updateHasNew_ && !release_.tag.empty();
    const ReleaseInfo* entry = fresh ? &release_ : history_.empty() ? nullptr : &history_.front();
    const std::vector<std::wstring>& topics =
        !fresh && !historyTopics_.empty() ? historyTopics_.front() : noTopics;

    const std::wstring badge = fresh ? L"NOVA VERSÃO" : L"NOVIDADES";
    const float badgeW = fresh ? 98.0f : 84.0f;
    const RectF badgeRect = R(x + 18, y + 16, badgeW, 22);
    ui::fillRoundRect(graphics, badgeRect, S(6), ui::color(kAccent, fresh ? 60 : 24));
    ui::strokeRoundRect(graphics, badgeRect, S(6), ui::color(kAccent, 200));
    ui::drawText(graphics, badge, fonts_.smallBoldText, ui::color(kAccentLight), badgeRect,
                 ui::TextAlign::Center, false, true, 0, true);
    if (entry) {
        const std::wstring date = formatReleaseDate(entry->publishedAt);
        ui::drawText(graphics, L"v" + entry->tag + (date.empty() ? L"" : L"   " + date),
                     fonts_.smallBoldText, ui::color(kMuted),
                     R(x + 28 + badgeW, y + 16, w - 46 - badgeW, 22), ui::TextAlign::Left,
                     false, true, 0, true);
    }

    std::wstring title = L"Histórico indisponível";
    if (fresh) title = L"A versão " + release_.tag + L" está disponível";
    else if (entry) title = L"O que mudou na versão " + entry->tag;
    ui::drawText(graphics, title, fonts_.subheading, ui::color(kText),
                 R(x + 18, y + 46, w - 36, 26));

    float lineY = y + 76;
    if (fresh) {
        ui::drawText(graphics,
                     L"Veja a página da versão e baixe o instalador na tela de atualizações.",
                     fonts_.smallText, ui::color(0xC8D3EC), R(x + 18, lineY, w - 36, 36),
                     ui::TextAlign::Left, true, true, 2);
    } else if (!entry) {
        ui::drawText(graphics, L"Este launcher não traz o histórico de versões embutido.",
                     fonts_.smallText, ui::color(0xC8D3EC), R(x + 18, lineY, w - 36, 18));
    } else {
        const size_t shown = std::min<size_t>(topics.size(), 3);
        for (size_t t = 0; t < shown; ++t) {
            ui::drawText(graphics, L"• " + topics[t], fonts_.smallText, ui::color(0xC8D3EC),
                         R(x + 18, lineY + static_cast<float>(t) * 18.0f, w - 36, 18));
        }
        if (topics.empty()) {
            ui::drawText(graphics, L"Sem tópicos listados nesta versão.", fonts_.smallText,
                         ui::color(kFaint), R(x + 18, lineY, w - 36, 18));
        }
    }

    const RectF link = R(x + 18, y + h - 34, 230, 20);
    const int linkId = addHit(link, ActUpdates, 1, true);
    ui::drawText(graphics, L"Ver o histórico de atualizações  →", fonts_.smallBoldText,
                 ui::color(hoverId_ == linkId ? kAccent : kAccentLight), link,
                 ui::TextAlign::Left, false, true, 0, true);
}

void App::Impl::drawPlayFooter(Gdiplus::Graphics& graphics, float x, float w, float height) {
    const float footerTop = height - kFooterHeight;
    const float right = x + w + kContentMargin;
    const RectF footer = R(kSidebarWidth, footerTop, right - kSidebarWidth, kFooterHeight);
    Gdiplus::SolidBrush fill(ui::color(kSidebar, 245));
    graphics.FillRectangle(&fill, footer);
    Gdiplus::Pen line(ui::color(kAccent, 120), S(1.5f));
    graphics.DrawLine(&line, footer.X, footer.Y, footer.X + footer.Width, footer.Y);

    const float buttonW = 250;
    const float buttonX = x + (w - buttonW) / 2;

    // Left: the two settings players change most, as shortcuts to Configurações.
    const float fieldW = std::min(230.0f, buttonX - x - 20);
    ui::drawText(graphics, L"AJUSTES DO JOGO", fonts_.smallBoldText, ui::color(kFaint),
                 R(x, footerTop + 10, fieldW, 16));
    const std::wstring renderer = std::wstring(settings_.gpuRenderer ? L"GPU" : L"Software") +
                                  L"  ·  " +
                                  (settings_.renderScale == 6 ? std::wstring(L"4K")
                                                             : std::to_wstring(settings_.renderScale) + L"x");
    auto field = [&](float fy, const std::wstring& label, const std::wstring& value, int slot) {
        const RectF rect = R(x, fy, fieldW, 26);
        const int id = addHit(rect, ActSettings, slot, !installing_ && !uninstalling_);
        const bool hot = hoverId_ == id;
        ui::fillRoundRect(graphics, rect, S(7), ui::color(hot ? 0x17233C : kField));
        ui::strokeRoundRect(graphics, rect, S(7), ui::color(hot ? 0x3A4D75 : kBorder));
        ui::drawText(graphics, label, fonts_.smallText, ui::color(kFaint),
                     R(x + 10, fy, 70, 26), ui::TextAlign::Left, false, true, 0, true);
        ui::drawText(graphics, value, fonts_.smallBoldText, ui::color(0xDDE7FF),
                     R(x + 80, fy, fieldW - 104, 26), ui::TextAlign::Left, false, true, 0, true);
        ui::drawText(graphics, L"›", fonts_.bodyBold, ui::color(kMuted),
                     R(x + fieldW - 22, fy, 14, 26), ui::TextAlign::Center, false, false, 0,
                     true);
    };
    field(footerTop + 30, L"Vídeo", renderer, 1);
    field(footerTop + 60, L"Idioma", languageName(settings_.language), 2);

    // Center: the big play button (brings the open game forward while it runs).
    const RectF play = R(buttonX, footerTop + 16, buttonW, 60);
    if (gameRunning_) {
        drawButton(graphics, play, L"TRAZER PARA FRENTE", 1, true, ActBringGame);
    } else {
        drawButton(graphics, play, L"▶  JOGAR", 4, report_.ready && !uninstalling_, ActPlay);
    }

    // Right: launcher version state and package state.
    const float infoX = buttonX + buttonW + 20;
    const float infoW = x + w - infoX;
    if (infoW < 60) return;
    std::wstring versionState = L"não verificado";
    uint32_t versionColor = kMuted;
    if (updateChecking_) {
        versionState = L"verificando...";
    } else if (updateHasNew_) {
        versionState = L"nova versão " + release_.tag;
        versionColor = kAccentLight;
    } else if (!release_.tag.empty()) {
        versionState = L"atualizado";
        versionColor = kSuccess;
    }
    const RectF versionRect = R(infoX, footerTop + 16, infoW, 20);
    if (updateHasNew_) addHit(versionRect, ActUpdates, 2, !installing_ && !uninstalling_);
    ui::drawText(graphics, L"v" DISNEY_LAUNCHER_VERSION_STRING L"  ·  " + versionState,
                 fonts_.bodyBold, ui::color(versionColor), versionRect, ui::TextAlign::Right);

    std::wstring packageState;
    uint32_t packageColor = kMuted;
    if (gameRunning_) {
        packageState = L"Jogo em execução";
        packageColor = kAccentLight;
    } else if (!report_.ready) {
        packageState = L"Pacote incompleto: veja Instalação";
        packageColor = kWarning;
    } else if (report_.warningCount > 0) {
        packageState = L"Disco SLUS_206.07  ·  " + std::to_wstring(report_.warningCount) +
                       L" aviso(s) de mídia";
        packageColor = kWarning;
    } else {
        packageState = L"Disco SLUS_206.07  ·  pacote pronto";
    }
    ui::drawText(graphics, packageState, fonts_.smallText, ui::color(packageColor),
                 R(infoX, footerTop + 40, infoW, 18), ui::TextAlign::Right);
    ui::drawText(graphics, report_.runtimeStamp, fonts_.smallText, ui::color(kFaint),
                 R(infoX, footerTop + 58, infoW, 18), ui::TextAlign::Right);
}

void App::Impl::drawReady(Gdiplus::Graphics& graphics, float x, float w, float height,
                          float top) {
    const float footerTop = height - kFooterHeight;
    const float heroWidth = x + w + kContentMargin - kSidebarWidth;
    const RectF hero = R(kSidebarWidth, 0, heroWidth, footerTop);

    // Backdrop: the cover, cropped to the hero and softened by drawing it through a small
    // bitmap, then darkened so the cards stay readable. No image beyond the cover is used.
    if (cover_ && hero.Width > 0 && hero.Height > 0) {
        const float imageW = static_cast<float>(cover_->GetWidth());
        const float imageH = static_cast<float>(cover_->GetHeight());
        const float aspect = hero.Width / hero.Height;
        float srcW = imageW;
        float srcH = imageW / aspect;
        if (srcH > imageH) {
            srcH = imageH;
            srcW = imageH * aspect;
        }
        const float srcX = (imageW - srcW) / 2;
        const float srcY = (imageH - srcH) * 0.3f;
        const INT softW = 96;
        const INT softH = std::max<INT>(1, static_cast<INT>(96.0f / aspect));
        Gdiplus::Bitmap soft(softW, softH, PixelFormat32bppARGB);
        {
            Gdiplus::Graphics thumb(&soft);
            thumb.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            thumb.DrawImage(cover_.get(),
                            RectF(0, 0, static_cast<float>(softW), static_cast<float>(softH)),
                            srcX, srcY, srcW, srcH, Gdiplus::UnitPixel);
        }
        Gdiplus::ImageAttributes wrap;
        wrap.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBilinear);
        graphics.DrawImage(&soft, hero, 0.0f, 0.0f, static_cast<float>(softW),
                           static_cast<float>(softH), Gdiplus::UnitPixel, &wrap);
    }
    Gdiplus::LinearGradientBrush shade(RectF(hero.X - 1, hero.Y, hero.Width + 2, hero.Height),
                                       ui::color(kBgTop, 236), ui::color(kBgTop, 150),
                                       Gdiplus::LinearGradientModeHorizontal);
    graphics.FillRectangle(&shade, hero);
    const RectF fade = R(kSidebarWidth, footerTop - 140, heroWidth, 140);
    Gdiplus::LinearGradientBrush fadeBrush(RectF(fade.X, fade.Y - 1, fade.Width, fade.Height + 2),
                                           ui::color(kBgBottom, 0), ui::color(kBgBottom, 235),
                                           Gdiplus::LinearGradientModeVertical);
    graphics.FillRectangle(&fadeBrush, fade);

    // Box art on the right, sharp.
    float coverW = 0;
    float coverBottom = 0;
    if (cover_) {
        const float coverH = std::min(360.0f, footerTop - top - 48);
        coverW = coverH * 315.0f / 451.0f;
        if (coverH > 120 && w - coverW > 360) {
            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            const RectF box = R(x + w - coverW, top + 4, coverW, coverH);
            Gdiplus::SolidBrush shadow(ui::color(0x000000, 110));
            graphics.FillRectangle(&shadow,
                                   RectF(box.X + S(6), box.Y + S(8), box.Width, box.Height));
            graphics.DrawImage(cover_.get(), box);
            ui::strokeRoundRect(graphics, box, S(3), ui::color(kBorder, 220));
            coverBottom = top + 4 + coverH;
        } else {
            coverW = 0;
        }
    }
    graphics.SetInterpolationMode(Gdiplus::InterpolationModeDefault);

    const float columnW = std::min(460.0f, coverW > 0 ? w - coverW - 28 : w);
    drawNewsCard(graphics, x, top, columnW);

    // Conquistas (RetroAchievements): opcional, mas sem conta conectada o jogo não registra
    // nenhuma conquista. Fica sob a capa, onde sobra espaço até o rodapé; sem esse espaço, entra
    // na coluna da esquerda, abaixo da lista do pacote.
    constexpr float kAchievementsCardHeight = 104.0f;
    auto drawAchievementsCard = [&](float cardX, float cardY, float cardW) {
        const bool connected = raAccount_.connected();
        const uint32_t accent = connected ? kSuccess : kAccent;
        const RectF box = R(cardX, cardY, cardW, kAchievementsCardHeight);
        ui::fillRoundRect(graphics, box, S(10), ui::color(kBgTop, 200));
        ui::fillRoundRect(graphics, box, S(10), ui::color(accent, 16));
        ui::strokeRoundRect(graphics, box, S(10), ui::color(accent, 110));
        drawStatusDot(graphics, cardX + 14, cardY + 18, ui::color(connected ? kSuccess : kMuted));
        ui::drawText(graphics, connected ? L"Conquistas ligadas" : L"Conquistas",
                     fonts_.bodyBold, ui::color(0xE9EEFF), R(cardX + 30, cardY + 10, cardW - 40, 20));
        ui::drawText(graphics,
                     connected ? L"RetroAchievements · " + raAccount_.username +
                                     (raAccount_.hardcore ? L" · hardcore" : L"")
                               : std::wstring(L"Opcional. Sem conta da RetroAchievements o jogo "
                                              L"não registra conquistas."),
                     fonts_.smallText, ui::color(kMuted), R(cardX + 30, cardY + 31, cardW - 42, 30),
                     ui::TextAlign::Left, true, true, 2);
        drawButton(graphics, R(cardX + 12, cardY + kAchievementsCardHeight - 44, cardW - 24, 34),
                   connected ? L"Gerenciar conta" : L"Entrar / criar conta", connected ? 1 : 0,
                   !gameRunning_, ActRetroAchievements);
    };
    const bool achievementsUnderCover =
        coverW > 0 && coverBottom + 20 + kAchievementsCardHeight <= footerTop - 12;
    if (achievementsUnderCover) drawAchievementsCard(x + w - coverW, coverBottom + 20, coverW);

    // Package status under the news card.
    float rowY = top + 172 + 24;
    ui::drawText(graphics, report_.ready ? L"PACOTE PRONTO" : L"REVISAR O PACOTE",
                 fonts_.smallBoldText, ui::color(report_.ready ? kSuccess : kWarning),
                 R(x, rowY, columnW, 16));
    rowY += 26;
    for (const wchar_t* label : {L"Runtime do jogo", L"Dados originais", L"Assets nativos",
                                 L"Catálogo de áudio"}) {
        const CheckItem* item = report_.find(label);
        if (!item) continue;
        Gdiplus::Color dotColor = item->status == CheckStatus::Ok
                                      ? ui::color(kSuccess)
                                      : item->status == CheckStatus::Warning ? ui::color(kWarning)
                                                                             : ui::color(kDanger);
        drawChecklistRow(graphics, x, rowY, columnW, label, item->detail, dotColor);
        rowY += 44;
    }
    if (report_.warningCount > 0) {
        ui::drawText(graphics,
                     std::to_wstring(report_.warningCount) +
                         L" aviso(s) de mídia. O jogo pode abrir com áudio ou vídeo incompletos.",
                     fonts_.smallText, ui::color(kWarning), R(x, rowY, columnW, 18));
        rowY += 22;
    }
    if (!achievementsUnderCover) {
        drawAchievementsCard(x, rowY + 6, columnW);
        rowY += kAchievementsCardHeight + 12;
    }
    const float actionsY = std::min(rowY + 6, footerTop - 92);
    drawButton(graphics, R(x, actionsY, 190, 34), L"Abrir pasta do jogo", 1, true,
               ActOpenGameFolder);
    ui::drawText(graphics,
                 L"Os saves ficam em " + relativeDisplayPath(layout_.savesDir, layout_.dataRoot) +
                     L". A ISO e os dados do jogo não acompanham o launcher.",
                 fonts_.smallText, ui::color(kFaint), R(x, actionsY + 42, columnW, 34),
                 ui::TextAlign::Left, true, true, 2);

    drawPlayFooter(graphics, x, w, height);
}

bool App::Impl::draftChanged() const {
    return draft_.renderScale != settings_.renderScale ||
           draft_.gpuRenderer != settings_.gpuRenderer ||
           draft_.nativeVblank != settings_.nativeVblank ||
           draft_.windowMode != settings_.windowMode ||
           draft_.fpsLimit != settings_.fpsLimit ||
           draft_.widescreen != settings_.widescreen ||
           draft_.hdTextures != settings_.hdTextures ||
           draft_.hangDiagnostics != settings_.hangDiagnostics ||
           draft_.performanceReport != settings_.performanceReport ||
           draft_.checkUpdatesOnStart != settings_.checkUpdatesOnStart ||
           draft_.closeLauncherOnPlay != settings_.closeLauncherOnPlay ||
           draft_.language != settings_.language;
}

std::wstring App::Impl::languageName(const std::wstring& code) const {
    if (code.empty()) return L"Inglês (original)";
    for (const LanguageOption& option : availableLanguages()) {
        if (_wcsicmp(option.code.c_str(), code.c_str()) == 0) return option.name;
    }
    return code; // unknown code left in config.ini
}

void App::Impl::drawSettings(Gdiplus::Graphics& graphics, float left, float width,
                             float height, float top) {
    const float cardHeight = height - top - 24;
    const RectF card = R(left, top, width, cardHeight);
    drawCard(graphics, card);
    const float x = left + 26;
    const float w = width - 52;
    // No Voltar button: the sidebar and Esc leave the page; Cancelar discards the draft.
    ui::drawText(graphics, L"Configurações", *fonts_.heading, ui::color(kText),
                 R(x, top + 20, w * 0.5f, 30));
    ui::drawText(graphics, L"As alterações valem na próxima vez que o jogo for aberto.",
                 fonts_.smallText, ui::color(kFaint), R(x + w * 0.5f, top + 28, w * 0.5f, 18),
                 ui::TextAlign::Right);

    // Category tabs.
    static constexpr const wchar_t* tabNames[] = {L"Vídeo", L"Idioma", L"Launcher",
                                                  L"Pastas e dados"};
    float tabX = x;
    for (int tab = 0; tab < SettingsTabCount; ++tab) {
        const float tabW = tab == SettingsTabFolders ? 136.0f : 104.0f;
        const RectF rect = R(tabX, top + 62, tabW, 34);
        const bool selected = settingsTab_ == tab;
        const int id = addHit(rect, ActSettingsTab, tab, !selected && !uninstalling_);
        const bool hot = hoverId_ == id && !selected;
        if (selected) {
            ui::fillRoundRect(graphics, rect, S(8), ui::color(kAccent, 30));
            ui::fillRoundRect(graphics, R(tabX + 14, top + 62 + 31, tabW - 28, 3), S(1.5f),
                              ui::color(kAccent));
        } else if (hot) {
            ui::fillRoundRect(graphics, rect, S(8), ui::color(0x1A2540));
        }
        ui::drawText(graphics, tabNames[tab], fonts_.buttonSmall,
                     ui::color(selected ? kText : hot ? 0xE7EDFF : kMuted), rect,
                     ui::TextAlign::Center, false, true, 0, true);
        tabX += tabW + 6;
    }
    Gdiplus::Pen divider(ui::color(kBorder, 200), 1.0f);
    graphics.DrawLine(&divider, S(x), S(top + 104), S(x + w), S(top + 104));

    // One option per row: name and hint on the left, controls aligned to the right edge.
    const float controlsW = std::min(300.0f, w * 0.42f);
    const float controlsX = x + w - controlsW;
    const float labelW = w - controlsW - 24;
    float y = top + 116;
    // A aba Vídeo tem sete linhas: ficam mais juntas para caber na altura mínima da janela.
    const bool compact = settingsTab_ == SettingsTabVideo;
    const float rowHeight = compact ? 58.0f : 64.0f;
    const float labelTop = compact ? 4.0f : 8.0f;
    const float pillTop = compact ? 11.0f : 14.0f;
    auto row = [&](const std::wstring& label, const std::wstring& hint) {
        ui::drawText(graphics, label, fonts_.bodyBold, ui::color(0xE9EEFF),
                     R(x, y + labelTop, labelW, 20));
        ui::drawText(graphics, hint, *fonts_.smallText, ui::color(kFaint),
                     R(x, y + labelTop + (compact ? 19.0f : 20.0f), labelW, 30), ui::TextAlign::Left,
                     true, true, 2);
        const float rowY = y;
        y += rowHeight;
        graphics.DrawLine(&divider, S(x), S(y - 4), S(x + w), S(y - 4));
        return rowY;
    };
    // Pills share the controls column; the first label sits at its left edge.
    auto pills = [&](float rowY, std::initializer_list<std::pair<const wchar_t*, bool>> items,
                     std::initializer_list<int> actions) {
        const float gap = 8;
        const float pillW = (controlsW - gap * (items.size() - 1)) / items.size();
        float px = controlsX;
        auto action = actions.begin();
        for (const auto& item : items) {
            drawPill(graphics, R(px, rowY + pillTop, pillW, 30), item.first, item.second, *action, 0);
            px += pillW + gap;
            ++action;
        }
    };

    RectF languageField;
    bool languageFieldShown = false;
    const bool uninstallEnabled = !gameRunning_ && !installing_ && !uninstalling_ &&
                                  !externalGameRunning_;

    switch (settingsTab_) {
    case SettingsTabVideo: {
        pills(row(L"Qualidade de renderização",
                  L"Resolução interna: quanto maior, mais nítida e pesada. 4K/60 usa 6x, limite "
                  L"de 60 FPS e 16:9."),
              {{L"1x", draft_.renderScale == 1},
               {L"2x", draft_.renderScale == 2},
               {L"3x", draft_.renderScale == 3},
               {L"4K/60", draft_.renderScale == 6}},
              {ActScale1, ActScale2, ActScale3, ActScale4k60});
        pills(row(L"Renderizador", L"GPU usa OpenGL 4.6; software é um fallback mais lento."),
              {{L"GPU", draft_.gpuRenderer}, {L"Software", !draft_.gpuRenderer}},
              {ActGpu, ActSoftware});
        pills(row(L"V-Sync nativo", L"Alinha o ritmo do jogo ao refresh do monitor."),
              {{L"Ligado", draft_.nativeVblank}, {L"Desligado", !draft_.nativeVblank}},
              {ActVblankOn, ActVblankOff});
        pills(row(L"Modo de janela",
                  L"Sem borda e tela cheia cobrem o monitor na resolução atual, sem modo exclusivo, "
                  L"e aceitam captura de tela."),
              {{L"Janela", draft_.windowMode == 0},
               {L"Sem borda", draft_.windowMode == 1},
               {L"Tela cheia", draft_.windowMode == 2}},
              {ActWindowed, ActBorderless, ActFullscreen});
        pills(row(L"Limite de FPS",
                  L"Quadros mostrados na janela. O jogo segue no ritmo do PS2 (60 Hz); 30 alivia "
                  L"a máquina com um pouco mais de atraso no controle."),
              {{L"30", draft_.fpsLimit == 30}, {L"60", draft_.fpsLimit == 60}},
              {ActFps30, ActFps60});
        pills(row(L"Proporção da tela",
                  L"16:9 usa o modo widescreen do próprio jogo e mostra mais cenário dos lados; os "
                  L"menus ficam um pouco esticados."),
              {{L"16:9", draft_.widescreen}, {L"4:3", !draft_.widescreen}},
              {ActWideOn, ActWideOff});
        pills(row(L"Texturas",
                  L"HD deixa todas as texturas do jogo mais nítidas, sem baixar nada (só com o "
                  L"renderizador GPU)."),
              {{L"Originais", !draft_.hdTextures}, {L"HD", draft_.hdTextures}},
              {ActTexturesOriginal, ActTexturesHd});
        break;
    }
    case SettingsTabLauncher: {
        pills(row(L"Verificar atualizações", L"Consulta o GitHub ao abrir o launcher."),
              {{L"Ao abrir", draft_.checkUpdatesOnStart},
               {L"Manual", !draft_.checkUpdatesOnStart}},
              {ActUpdatesOn, ActUpdatesOff});
        pills(row(L"Ao abrir o jogo",
                  L"Fechar o launcher libera a memória dele; o jogo continua aberto e os logs "
                  L"continuam sendo gravados."),
              {{L"Manter aberto", !draft_.closeLauncherOnPlay},
               {L"Fechar launcher", draft_.closeLauncherOnPlay}},
              {ActCloseOnPlayOff, ActCloseOnPlayOn});
        pills(row(L"Diagnóstico de travamentos",
                  L"Grava relatórios em logs\\hang-reports quando a GPU para. Pesa na jogabilidade: use só para investigar."),
              {{L"Ligado", draft_.hangDiagnostics}, {L"Desligado", !draft_.hangDiagnostics}},
              {ActDiagOn, ActDiagOff});
        pills(row(L"Relatório de desempenho",
                  L"Registra FPS e tempo de quadro no log do jogo a cada 10 s. Leve."),
              {{L"Ligado", draft_.performanceReport}, {L"Desligado", !draft_.performanceReport}},
              {ActPerfReportOn, ActPerfReportOff});
        break;
    }
    case SettingsTabLanguage: {
        const float rowY = row(L"Idioma do jogo",
                               L"Traduz menus, falas e metas; o que não foi traduzido fica em inglês.");
        languageField = R(controlsX, rowY + 14, controlsW, 32);
        languageFieldShown = true;
        const int fieldId = addHit(languageField, ActLanguageMenu, 0, true);
        const bool hot = hoverId_ == fieldId || languageMenuOpen_;
        ui::fillRoundRect(graphics, languageField, S(8), ui::color(hot ? 0x17233C : kField));
        ui::strokeRoundRect(graphics, languageField, S(8),
                            ui::color(languageMenuOpen_ ? kAccent : hot ? 0x3A4D75 : kBorder,
                                      languageMenuOpen_ ? 200 : 255));
        ui::drawText(graphics, languageName(draft_.language), fonts_.bodyBold,
                     ui::color(0xE9EEFF), R(controlsX + 12, rowY + 14, controlsW - 44, 32),
                     ui::TextAlign::Left, false, true, 0, true);
        ui::drawText(graphics, languageMenuOpen_ ? L"▴" : L"▾", fonts_.bodyBold,
                     ui::color(kMuted), R(controlsX + controlsW - 30, rowY + 14, 20, 32),
                     ui::TextAlign::Center, false, false, 0, true);
        break;
    }
    case SettingsTabFolders: {
        auto pathRow = [&](const std::wstring& label, const fs::path& path, int action) {
            const float rowY = row(label, relativeDisplayPath(path, layout_.dataRoot));
            if (action != ActNone) {
                drawButton(graphics, R(controlsX + controlsW - 110, rowY + 14, 110, 30), L"Abrir",
                           1, true, action);
            }
        };
        pathRow(L"Dados do jogo", layout_.gameDir, ActOpenGameFolder);
        pathRow(L"Saves", layout_.savesDir, ActOpenSaves);
        pathRow(L"Logs", layout_.logsDir, ActOpenLogsFolder);
        pathRow(L"Arquivo de configuração", layout_.configPath, ActNone);
        const float controlsRow =
            row(L"Controles", L"Teclado: WASD/setas, Espaço/X, C, Enter, Tab, Q/E. Controle Xbox: "
                              L"botões por posição, com zona morta de 18%.");
        drawButton(graphics, R(controlsX, controlsRow + 14, controlsW, 30),
                   L"Abrir guia de controles", 1, true, ActOpenControls);
        std::wstring uninstallHint =
            L"Remove dados e assets; saves, configuração, logs e runtime são mantidos.";
        if (uninstalling_) uninstallHint = L"Aguarde a conclusão da desinstalação.";
        else if (externalGameRunning_) {
            uninstallHint = runtimeCheckError_.empty() ? L"Feche o jogo antes de desinstalar."
                                                       : firstLine(runtimeCheckError_);
        }
        const float uninstallRow = row(L"Desinstalar jogo", uninstallHint);
        drawButton(graphics, R(controlsX, uninstallRow + 14, controlsW, 30), L"Desinstalar jogo",
                   2, uninstallEnabled, ActUninstall);
        break;
    }
    default:
        break;
    }

    const float buttonsY = top + cardHeight - 58;
    drawButton(graphics, R(x + w - 130, buttonsY, 130, 40), L"Salvar", 0, !uninstalling_,
               ActSaveSettings);
    drawButton(graphics, R(x + w - 272, buttonsY, 130, 40), L"Cancelar", 1, !uninstalling_,
               ActCancelSettings);
    if (draftChanged()) {
        ui::drawText(graphics, L"Alterações não salvas", *fonts_.smallText, ui::color(kWarning),
                     R(x, buttonsY + 10, w - 290, 20), ui::TextAlign::Right);
    }

    // The open language list is painted last so it covers the rows (and their hit targets)
    // below the field.
    if (languageFieldShown && languageMenuOpen_) {
        const std::vector<LanguageOption>& languages = availableLanguages();
        const size_t count = languages.size() + 1;
        const float itemH = 32;
        const float listHeight = S(itemH * static_cast<float>(count) + 8);
        // With many languages the list can outgrow the window: slide it up instead of clipping it.
        const float listTop = std::max(S(8), std::min(languageField.Y + languageField.Height + S(4),
                                                      height - S(12) - listHeight));
        const RectF list(languageField.X, listTop, languageField.Width, listHeight);
        Gdiplus::SolidBrush shadow(ui::color(0x000000, 90));
        graphics.FillRectangle(&shadow, RectF(list.X + S(3), list.Y + S(5), list.Width,
                                              list.Height));
        ui::fillRoundRect(graphics, list, S(8), ui::color(kCardSoft));
        ui::strokeRoundRect(graphics, list, S(8), ui::color(kAccent, 160));
        addHit(list, ActLanguageMenu, 1, true); // padding closes the list instead of falling through
        for (size_t i = 0; i < count && i < 16; ++i) {
            const int value = static_cast<int>(i);
            const std::wstring name = i == 0 ? languageName(L"") : languages[i - 1].name;
            const bool selected = i == 0 ? draft_.language.empty()
                                         : _wcsicmp(draft_.language.c_str(),
                                                    languages[i - 1].code.c_str()) == 0;
            const RectF item(list.X + S(4), list.Y + S(4) + S(itemH) * static_cast<float>(i),
                             list.Width - S(8), S(itemH));
            const int id = addHit(item, ActLanguage, value, true);
            if (hoverId_ == id || selected) {
                ui::fillRoundRect(graphics, item, S(6),
                                  ui::color(selected ? kAccent : 0x223052, selected ? 40 : 255));
            }
            ui::drawText(graphics, (selected ? L"✓  " : L"     ") + name,
                         fonts_.body, ui::color(selected ? kAccentLight : 0xE9EEFF),
                         RectF(item.X + S(8), item.Y, item.Width - S(16), item.Height),
                         ui::TextAlign::Left, false, true, 0, true);
        }
    }
}

void App::Impl::drawUpdates(Gdiplus::Graphics& graphics, float left, float width, float height,
                            float top) {
    static const std::vector<std::wstring> noTopics;

    const float cardHeight = height - top - 24;
    const RectF card = R(left, top, width, cardHeight);
    drawCard(graphics, card);
    const float x = left + 26;
    const float w = width - 52;
    ui::drawText(graphics, L"Atualizações", *fonts_.heading, ui::color(kText),
                 R(x, top + 20, w, 30));

    ui::drawText(graphics, L"Versão instalada: " DISNEY_LAUNCHER_VERSION_STRING, fonts_.bodyBold,
                 ui::color(kText), R(x, top + 68, w, 20));
    if (!updateStatus_.empty()) {
        ui::drawText(graphics, updateStatus_, fonts_.body, ui::color(kMuted),
                     R(x, top + 94, w, 40), ui::TextAlign::Left, true, true, 2);
    } else if (history_.empty()) {
        ui::drawText(graphics, L"Nenhuma consulta foi feita nesta sessão.", fonts_.body,
                     ui::color(kMuted), R(x, top + 94, w, 20));
    } else {
        ui::drawText(graphics,
                     L"Histórico das versões publicadas. Clique em uma linha para abrir a página dela.",
                     fonts_.body, ui::color(kMuted), R(x, top + 94, w, 20));
    }

    const float buttonsY = top + cardHeight - 58;
    const float footerReserve = (downloading_ || !downloadedInstaller_.empty()) ? 74.0f : 26.0f;
    const float listTop = top + 132;
    const float listBottom = buttonsY - footerReserve;
    const float viewHeight = std::max(60.0f, listBottom - listTop);
    const RectF viewport = R(x, listTop, w, viewHeight);
    ui::fillRoundRect(graphics, viewport, S(12), ui::color(0x0B1120));
    ui::strokeRoundRect(graphics, viewport, S(12), ui::color(kBorder, 160));

    auto rowHeight = [](size_t topicCount) {
        const size_t lines = topicCount == 0 ? 1 : std::min(topicCount, static_cast<size_t>(kHistoryTopicsPerRelease));
        return 30.0f + static_cast<float>(lines) * 17.0f + 12.0f;
    };

    float total = 0.0f;
    for (size_t i = 0; i < history_.size() && i < static_cast<size_t>(kMaxHistoryReleases); ++i) {
        total += rowHeight(i < historyTopics_.size() ? historyTopics_[i].size() : 0);
    }
    if (!history_.empty()) total += 22.0f;
    historyContent_ = total;
    historyViewport_ = viewHeight;
    historyScroll_ = std::clamp(historyScroll_, 0.0f, std::max(0.0f, total - viewHeight));

    graphics.SetClip(viewport, Gdiplus::CombineModeReplace);
    if (history_.empty()) {
        ui::drawText(graphics,
                     updateChecking_
                         ? L"Consultando as versões publicadas no GitHub..."
                         : L"Este launcher não traz o histórico de versões embutido.",
                     fonts_.body, ui::color(kFaint), R(x + 16, listTop + 18, w - 32, 60),
                     ui::TextAlign::Left, true);
    }
    float cursor = listTop - historyScroll_;
    for (size_t i = 0; i < history_.size() && i < static_cast<size_t>(kMaxHistoryReleases); ++i) {
        const ReleaseInfo& rel = history_[i];
        const std::vector<std::wstring>& topics =
            i < historyTopics_.size() ? historyTopics_[i] : noTopics;
        const float rowH = rowHeight(topics.size());
        const float rowY = cursor;
        cursor += rowH;
        if (rowY + rowH < listTop || rowY > listBottom) continue;

        const int value = static_cast<int>(i);
        const int id = rel.htmlUrl.empty() ? 0 : hitId(ActOpenHistoryRelease, value);
        const bool hot = id != 0 && hoverId_ == id;
        const RectF rowBox = R(x + 8, rowY, w - 16, rowH - 8);
        ui::fillRoundRect(graphics, rowBox, S(10), ui::color(hot ? 0x17233C : 0x101A2C));
        ui::strokeRoundRect(graphics, rowBox, S(10), ui::color(hot ? 0x3A4D75 : kBorder, 180));
        if (!rel.htmlUrl.empty()) addHit(rowBox, ActOpenHistoryRelease, value, true);

        const int cmp = compareVersions(DISNEY_LAUNCHER_VERSION_STRING, rel.tag);
        const uint32_t accent = cmp < 0 ? kAccentLight : cmp == 0 ? kSuccess : kMuted;
        const std::wstring tag = rel.tag +
            (rel.title.empty() || rel.title == rel.tag ? L"" : L"  ·  " + rel.title);
        ui::drawText(graphics, tag, fonts_.bodyBold, ui::color(accent),
                     R(x + 22, rowY + 7, w * 0.55f, 22));
        const std::wstring meta = (formatReleaseDate(rel.publishedAt).empty()
                                       ? L""
                                       : formatReleaseDate(rel.publishedAt) + L"  ·  ") +
                                  (cmp < 0 ? L"nova" : cmp == 0 ? L"instalada" : L"anterior");
        ui::drawText(graphics, meta, *fonts_.smallBoldText, ui::color(accent),
                     R(x + w * 0.55f + 10, rowY + 10, w - 32 - (w * 0.55f + 10), 18),
                     ui::TextAlign::Right);

        if (topics.empty()) {
            ui::drawText(graphics, L"Sem tópicos listados nesta versão.", *fonts_.smallText,
                         ui::color(kFaint), R(x + 34, rowY + 31, w - 58, 17));
        }
        const size_t shown =
            std::min(topics.size(), static_cast<size_t>(kHistoryTopicsPerRelease));
        for (size_t t = 0; t < shown; ++t) {
            ui::drawText(graphics, L"• " + topics[t], *fonts_.smallText, ui::color(0xC8D3EC),
                         R(x + 34, rowY + 31 + static_cast<float>(t) * 17.0f, w - 58, 17));
        }
    }
    if (!history_.empty()) {
        ui::drawText(graphics,
                     L"Histórico embutido nesta versão do launcher. \"Verificar novamente\" "
                     L"só pergunta ao GitHub se há versão nova; nenhum dado do jogo é enviado.",
                     *fonts_.smallText, ui::color(kFaint), R(x + 10, cursor + 2, w - 20, 18));
    }
    graphics.ResetClip();

    if (total > viewHeight) {
        const float track = viewHeight - 12.0f;
        const float thumb = std::max(28.0f, track * viewHeight / total);
        const float maxScroll = total - viewHeight;
        const float ratio = maxScroll > 0.0f ? historyScroll_ / maxScroll : 0.0f;
        const RectF bar = R(x + w - 12, listTop + 6 + ratio * (track - thumb), 5, thumb);
        ui::fillRoundRect(graphics, bar, S(2.5f), ui::color(kBorder, 230));
    }

    if (!downloadedInstaller_.empty()) {
        ui::drawText(graphics, L"Instalador baixado: " + downloadedInstaller_, *fonts_.smallText,
                     ui::color(kFaint), R(x, buttonsY - 46, w, 18));
    }
    if (downloading_) {
        const RectF bar = R(x, buttonsY - 22, w - 230, 8);
        ui::fillRoundRect(graphics, bar, S(4), ui::color(0x1B2640));
        RectF fill = bar;
        fill.Width = bar.Width * std::clamp(downloadPercent_, 0, 100) / 100.0f;
        if (fill.Width > S(2)) ui::fillRoundRect(graphics, fill, S(4), ui::color(kAccent));
    }

    drawButton(graphics, R(x, buttonsY, 170, 40),
               updateChecking_ ? L"Verificando..." : L"Verificar novamente", 1,
               !updateChecking_, ActCheckUpdates);
    if (!release_.htmlUrl.empty()) {
        drawButton(graphics, R(x + 182, buttonsY, 170, 40), L"Abrir página da versão", 1, true,
                   ActOpenRelease);
    }
    if (updateHasNew_) {
        const ReleaseAsset* asset = release_.findAssetWithSuffix(L".exe");
        if (asset) {
            drawButton(graphics, R(x + w - 210, buttonsY, 210, 40),
                       downloading_ ? L"Baixando..." : L"Baixar instalador", 0, !downloading_,
                       ActDownloadInstaller);
        } else {
            ui::drawText(graphics, L"Esta versão não publica um instalador .exe.",
                         fonts_.smallText, ui::color(kFaint), R(x + w - 300, buttonsY + 10, 290, 20),
                         ui::TextAlign::Right);
        }
    }
}

void App::Impl::drawUpdateModal(Gdiplus::Graphics& graphics, float width, float height) {
    if (updateModal_ == UpdateModalNone) return;
    hits_.clear();

    Gdiplus::SolidBrush overlay(ui::color(0x03060D, 180));
    graphics.FillRectangle(&overlay, RectF(0, 0, width, height));

    const bool checking = updateModal_ == UpdateModalChecking;
    const float cardWidth = 430;
    const float cardHeight = checking ? 220 : 280;
    const float cardX = (width - cardWidth) / 2;
    const float cardY = (height - cardHeight) / 2;
    const RectF card = R(cardX, cardY, cardWidth, cardHeight);
    drawCard(graphics, card);

    if (checking) {
        const RectF spinner = R(cardX + 191, cardY + 30, 48, 48);
        Gdiplus::Pen track(ui::color(kBorder), S(4));
        Gdiplus::Pen arc(ui::color(kAccentLight), S(4));
        graphics.DrawEllipse(&track, spinner);
        graphics.DrawArc(&arc, spinner, static_cast<float>(updateSpinnerAngle_), 250);
        ui::drawText(graphics, L"Verificando atualizações", fonts_.heading, ui::color(kText),
                     R(cardX + 24, cardY + 94, cardWidth - 48, 30), ui::TextAlign::Center);
        ui::drawText(graphics, L"Consultando a versão mais recente no GitHub...", fonts_.body,
                     ui::color(kMuted), R(cardX + 24, cardY + 132, cardWidth - 48, 44),
                     ui::TextAlign::Center, true);
        return;
    }

    const RectF status = R(cardX + 193, cardY + 28, 44, 44);
    ui::fillEllipse(graphics, status, ui::color(kSuccess, 38));
    Gdiplus::Pen statusBorder(ui::color(kSuccess), S(1.5f));
    graphics.DrawEllipse(&statusBorder, status);
    ui::drawText(graphics, L"\x2713", fonts_.subheading, ui::color(kSuccess), status,
                 ui::TextAlign::Center);
    ui::drawText(graphics, L"Nenhuma atualização encontrada", fonts_.heading, ui::color(kText),
                 R(cardX + 24, cardY + 90, cardWidth - 48, 30), ui::TextAlign::Center);
    const std::wstring detail = release_.tag.empty()
        ? L"Ainda não há versões publicadas no GitHub. Esta é a build local "
          DISNEY_LAUNCHER_VERSION_STRING L"."
        : L"A versão instalada é a " DISNEY_LAUNCHER_VERSION_STRING
          L", a mais recente disponível.";
    ui::drawText(graphics, detail, fonts_.body, ui::color(kMuted),
                 R(cardX + 32, cardY + 128, cardWidth - 64, 52), ui::TextAlign::Center, true);
    drawButton(graphics, R(cardX + 145, cardY + 214, 140, 42), L"Entendi", 0, true,
               ActCloseUpdateModal);
}

namespace {
struct ModInfo { const wchar_t* id; const wchar_t* name; const wchar_t* description; };
// Catálogo dos mods que o runtime conhece (src/host/disc_overlay.cpp lê DISNEY_MODS_ATIVOS).
constexpr ModInfo kMods[] = {
    {L"cj", L"CJ (Carl Johnson)",
     L"Adiciona o CJ como 15º skatista jogável, com corpo próprio sobre o esqueleto, as animações e os truques do Kid, "
     L"cartão na roleta de seleção, vídeo e música próprios e vozes de queda e manobra. Precisa dos arquivos em "
     L"mods\\disneys-extreme-skate-adventure-cj-skater (modelo em models\\cj, vozes\\, musica\\cj.wav e video\\cj.pss; ver docs/mod-cj.md)."},
    {L"dante", L"Dante (Devil May Cry)",
     L"Adiciona o Dante como skatista jogável, com corpo próprio sobre o esqueleto, as animações e os truques do Kid. "
     L"Tem cartão na roleta de seleção, música, vídeo e vozes próprios. Precisa dos arquivos em "
     L"mods\\disneys-extreme-skate-adventure-dante-skater (ver docs/mod-dante.md)."},
    {L"players-co-op", L"Co-op 2 jogadores: disputa de pontos",
     L"Renomeia o modo de dois jogadores para Multiplayer e acrescenta a disputa CO-OP: vence quem chegar primeiro à meta "
     L"de pontos, escolhida no jogo. O modo original continua no mesmo menu. Precisa da pasta "
     L"mods\\disneys-extreme-skate-adventure-players-co-op (ver docs/mod-players-co-op.md)."},
};
constexpr int kModCount = static_cast<int>(sizeof(kMods) / sizeof(kMods[0]));

bool isModEnabled(const std::wstring& list, const std::wstring& id) {
    return (L"," + list + L",").find(L"," + id + L",") != std::wstring::npos;
}

std::wstring setModEnabled(const std::wstring& list, const std::wstring& id, bool on) {
    std::wstring out;
    size_t pos = 0;
    while (pos <= list.size()) {
        size_t comma = list.find(L',', pos);
        if (comma == std::wstring::npos) comma = list.size();
        const std::wstring item = list.substr(pos, comma - pos);
        if (!item.empty() && item != id) out += (out.empty() ? L"" : L",") + item;
        pos = comma + 1;
    }
    if (on) out += (out.empty() ? L"" : L",") + id;
    return out;
}
} // namespace

void App::Impl::drawMods(Gdiplus::Graphics& graphics, float left, float width, float height, float top) {
    const float cardHeight = 118.0f + 112.0f * kModCount;
    const RectF card = R(left, top, width, std::min(cardHeight, height - top - 24));
    drawCard(graphics, card);
    const float x = left + 26;
    const float w = width - 52;
    ui::drawText(graphics, L"Mods", *fonts_.heading, ui::color(kText), R(x, top + 20, w, 30));
    ui::drawText(graphics,
                 L"Mudanças opcionais no jogo. Elas não alteram a ISO nem os arquivos extraídos: o port "
                 L"aplica o mod na memória ao abrir o jogo.",
                 fonts_.smallText, ui::color(kFaint), R(x, top + 54, w, 32), ui::TextAlign::Left, true);
    float y = top + 100;
    for (int i = 0; i < kModCount; ++i) {
        const bool on = isModEnabled(settings_.mods, kMods[i].id);
        ui::drawText(graphics, kMods[i].name, *fonts_.subheading, ui::color(kText), R(x, y, w - 250, 24));
        ui::drawText(graphics, kMods[i].description, fonts_.smallText, ui::color(kMuted),
                     R(x, y + 28, w - 250, 64), ui::TextAlign::Left, true);
        drawPill(graphics, R(x + w - 230, y, 108, 34), L"Ligado", on, ActModOn, i);
        drawPill(graphics, R(x + w - 114, y, 108, 34), L"Desligado", !on, ActModOff, i);
        y += 112;
    }
}

void App::Impl::drawLogs(Gdiplus::Graphics& graphics, float left, float width, float height,
                         float top) {
    const float cardHeight = height - top - 24;
    const RectF card = R(left, top, width, cardHeight);
    drawCard(graphics, card);
    const float x = left + 26;
    const float w = width - 52;
    ui::drawText(graphics, L"Logs e diagnóstico", *fonts_.heading, ui::color(kText),
                 R(x, top + 20, w - 384, 30));
    drawButton(graphics, R(x + w - 108, top + 18, 108, 34), L"Copiar", 1, true,
               ActCopyDiagnostics);
    drawButton(graphics, R(x + w - 224, top + 18, 108, 34), L"Pasta", 1, true, ActOpenLogsFolder);
    drawButton(graphics, R(x + w - 340, top + 18, 108, 34), L"Atualizar", 1, true,
               ActRefreshLogs);
    ui::drawText(graphics,
                 L"analysis\\launcher.log, analysis\\game-session.log e relatórios de travamento.",
                 fonts_.smallText, ui::color(kFaint), R(x, top + 54, w, 16));
}

int App::Impl::hitTest(POINT point) const {
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (point.x >= it->rect.X && point.x <= it->rect.X + it->rect.Width &&
            point.y >= it->rect.Y && point.y <= it->rect.Y + it->rect.Height) {
            return it->id;
        }
    }
    return 0;
}

void App::Impl::onMouseMove(POINT point) {
    const int id = hitTest(point);
    if (id != hoverId_) {
        hoverId_ = id;
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::Impl::onMouseLeave() {
    if (hoverId_ != 0) {
        hoverId_ = 0;
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

void App::Impl::onMouseDown(POINT point) {
    pressedId_ = hitTest(point);
    if (pressedId_) SetCapture(hwnd_);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::onMouseUp(POINT point) {
    const int released = hitTest(point);
    const int pressed = pressedId_;
    pressedId_ = 0;
    if (GetCapture() == hwnd_) ReleaseCapture();
    if (pressed && pressed == released) {
        onAction(pressed / 16, pressed % 16);
    } else if (!released && languageMenuOpen_) {
        languageMenuOpen_ = false; // click outside the open language list
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::setPage(int page) {
    page_ = page;
    languageMenuOpen_ = false;
    if (page_ == PageLogs) {
        if (logEdit_) ShowWindow(logEdit_, SW_SHOW);
        refreshLogEdit();
        layoutLogEdit();
    } else if (logEdit_) {
        ShowWindow(logEdit_, SW_HIDE);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::setNotice(const std::wstring& text, NoticeKind kind) {
    notice_ = text;
    noticeKind_ = kind;
    layoutLogEdit(); // the notice moves the content column down
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::setUpdateModal(UpdateModalState state) {
    updateModal_ = state;
    hoverId_ = 0;
    pressedId_ = 0;
    if (GetCapture() == hwnd_) ReleaseCapture();
    KillTimer(hwnd_, kUpdateSpinnerTimer);
    if (state == UpdateModalChecking) {
        updateSpinnerAngle_ = 0;
        SetTimer(hwnd_, kUpdateSpinnerTimer, 60, nullptr);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::refreshPackage() {
    if (uninstalling_) return;
    const bool wasReady = report_.ready;
    report_ = inspectPackageForLaunch(layout_);
    if (report_.ready) {
        setNotice(L"Pacote pronto: o jogo está pronto para abrir.", NoticeSuccess);
        // Instalação stays open when the player re-checks an installed package from it.
        if (page_ == PageHome && !wasReady) setPage(PageReady);
    } else {
        std::wstring message = L"O pacote ainda está incompleto.";
        for (const CheckItem& item : report_.items) {
            if (item.status == CheckStatus::Error) {
                message = item.label + L": " + item.detail;
                break;
            }
        }
        setNotice(message, NoticeError);
        if (page_ == PageReady) setPage(PageHome);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

bool App::Impl::canInstall() const {
    // Instalação is reachable from the sidebar after install; reinstalling over a ready
    // package goes through Desinstalar first.
    return !isoPath_.empty() && !installing_ && !uninstalling_ && !report_.ready;
}

bool App::Impl::validateSelectedIso() {
    isoValid_ = false;
    isoDetail_.clear();
    isoStatus_.clear();
    if (isoPath_.empty()) return false;
    if (!fileExists(isoPath_)) {
        isoStatus_ = L"A imagem selecionada não existe mais.";
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        return false;
    }
    IsoImage image;
    std::wstring error;
    if (!image.open(isoPath_, error)) {
        isoStatus_ = firstLine(error);
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        return false;
    }
    IsoValidation validation;
    if (!validateIso(image, validation)) {
        isoStatus_ = validation.errors.empty() ? L"Imagem não reconhecida."
                                               : validation.errors.front();
        if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE);
        return false;
    }
    isoValid_ = true;
    isoDetail_ = validation.summary();
    isoStatus_ = L"ISO validada: " + validation.serial +
                 (validation.version.empty() ? L"" : L" (versão " + validation.version + L")");
    logInfo(L"ISO selecionada e validada: " + isoPath_ + L" | " + validation.serial);
    InvalidateRect(hwnd_, nullptr, FALSE);
    return true;
}

void App::Impl::startInstall() {
    if (installing_ || uninstalling_) return;
    if (isoPath_.empty() || (!isoValid_ && !validateSelectedIso())) {
        setNotice(L"Selecione e valide uma imagem de disco NTSC-U antes de instalar.",
                  NoticeWarning);
        return;
    }
    std::wstring error;
    if (!layout_.ensureUserDirectories(error)) {
        setNotice(error, NoticeError);
        return;
    }
    if (!saveSettings()) return;

    installing_ = true;
    installFinished_ = false;
    installSucceeded_ = false;
    overallPercent_ = 0;
    installLog_.clear();
    for (int i = 0; i < 5; ++i) {
        stepStates_[i] = StepState::Pending;
        stepMessages_[i].clear();
    }
    installCancel_ = std::make_shared<CancelToken>();
    setPage(PageInstalling);
    setNotice(L"", NoticeInfo);

    const Layout layout = layout_;
    Settings settings = settings_;
    const fs::path iso = isoPath_;
    const HWND hwnd = hwnd_;
    auto cancel = installCancel_;
    try {
        installThread_ = std::thread([layout, settings, iso, hwnd, cancel]() mutable {
            InstallOptions options;
            options.isoPath = iso;
            auto post = [hwnd](std::unique_ptr<InstallEvent> event) {
                PostMessageW(hwnd, WM_APP_INSTALL_EVENT, 0,
                             reinterpret_cast<LPARAM>(event.release()));
            };
            InstallResult result;
            try {
                result = performInstall(
                    layout, settings, options, *cancel,
                    [&](const InstallEvent& event) {
                        post(std::make_unique<InstallEvent>(event));
                    });
            } catch (const std::exception& exception) {
                result.ok = false;
                result.message = L"Falha inesperada na instalação: " +
                                 toWide(exception.what());
            } catch (...) {
                result.ok = false;
                result.message = L"Falha inesperada na instalação.";
            }
            PostMessageW(hwnd, WM_APP_INSTALL_DONE, 0,
                         reinterpret_cast<LPARAM>(new InstallResult(std::move(result))));
        });
    } catch (const std::exception& exception) {
        installing_ = false;
        installFinished_ = true;
        setNotice(L"Não foi possível iniciar a instalação: " + toWide(exception.what()),
                  NoticeError);
    }
}

void App::Impl::cancelInstall() {
    if (installCancel_) installCancel_->cancel();
}

void App::Impl::startUninstall() {
    if (uninstalling_ || installing_ || gameRunning_) return;

    std::wstring processError;
    externalGameRunning_ = runtimeProcessRunning(layout_, processError);
    runtimeCheckError_ = processError;
    if (externalGameRunning_) {
        setNotice(processError.empty() ? L"Feche o jogo antes de desinstalar." : processError,
                  NoticeWarning);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }

    const std::wstring confirmation =
        L"Desinstalar os dados e os assets gerados do jogo?\n\n"
        L"Serão removidos:\n" +
        layout_.gameDir.wstring() + L"\n" + layout_.assetsDir.wstring() +
        L"\n\nSerão mantidos: launcher, runtime, saves, configuração e logs.\n"
        L"Para jogar novamente, será necessário selecionar e instalar a ISO.";
    if (MessageBoxW(hwnd_, confirmation.c_str(), L"Desinstalar jogo",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return;
    }

    uninstalling_ = true;
    setNotice(L"Desinstalando dados do jogo. Os saves e o runtime serão mantidos.", NoticeInfo);
    InvalidateRect(hwnd_, nullptr, FALSE);

    const Layout layout = layout_;
    const HWND hwnd = hwnd_;
    try {
        uninstallThread_ = std::thread([layout, hwnd]() {
            auto outcome = std::make_unique<UninstallOutcome>();
            try {
                outcome->ok = uninstallGame(layout, outcome->error);
            } catch (const std::exception& exception) {
                outcome->error = L"Falha inesperada na desinstalação: " +
                                 toWide(exception.what());
            } catch (...) {
                outcome->error = L"Falha inesperada na desinstalação.";
            }
            PostMessageW(hwnd, WM_APP_UNINSTALL_DONE, 0,
                         reinterpret_cast<LPARAM>(outcome.release()));
        });
    } catch (const std::exception& exception) {
        uninstalling_ = false;
        setNotice(L"Não foi possível iniciar a desinstalação: " + toWide(exception.what()),
                  NoticeError);
    }
}

void App::Impl::handleUninstallDone(std::unique_ptr<UninstallOutcome> outcome) {
    if (uninstallThread_.joinable()) uninstallThread_.join();
    uninstalling_ = false;
    externalGameRunning_ = false;
    runtimeCheckError_.clear();
    isoPath_.clear();
    isoValid_ = false;
    isoStatus_.clear();
    isoDetail_.clear();
    refreshPackage();
    setPage(PageHome);

    if (outcome->ok) {
        setNotice(L"Jogo desinstalado. Saves, configuração, logs e runtime foram mantidos.",
                  NoticeSuccess);
        logInfo(L"Desinstalação concluída; saves, configuração, logs e runtime preservados.");
        MessageBoxW(hwnd_,
                    L"Os dados do jogo foram removidos.\n\n"
                    L"Saves, configuração, logs e runtime foram mantidos.\n"
                    L"Para jogar novamente, selecione e instale a ISO.",
                    kWindowTitle, MB_OK | MB_ICONINFORMATION);
    } else {
        setNotice(L"Não foi possível concluir a desinstalação: " + firstLine(outcome->error),
                  NoticeError);
        logError(L"Falha na desinstalação: " + outcome->error);
        MessageBoxW(hwnd_,
                    (L"Não foi possível concluir a desinstalação:\n" + outcome->error +
                     L"\n\nAlguns dados podem ter sido removidos. Saves, configuração, logs e "
                     L"runtime não fazem parte da remoção.")
                        .c_str(),
                    kWindowTitle, MB_OK | MB_ICONERROR);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::handleInstallEvent(std::unique_ptr<InstallEvent> event) {
    const int index = static_cast<int>(event->step);
    if (index >= 0 && index < 5) {
        stepStates_[index] = event->state;
        if (!event->message.empty()) stepMessages_[index] = event->message;
    }
    overallPercent_ = event->overallPercent;
    if (!event->logLine.empty()) {
        installLog_.push_back(event->logLine);
        while (installLog_.size() > 200) installLog_.pop_front();
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::handleInstallDone(std::unique_ptr<InstallResult> result) {
    if (installThread_.joinable()) installThread_.join();
    installing_ = false;
    installFinished_ = true;
    installSucceeded_ = result->ok;
    if (result->ok) {
        overallPercent_ = 100;
        settings_.lastIsoPath = isoPath_;
        if (!saveSettings()) return;
        refreshPackage();
        if (!report_.ready) {
            setPage(PageHome);
            setNotice(L"A instalação terminou, mas a verificação final encontrou arquivos ausentes.",
                      NoticeError);
            return;
        }
        setPage(PageReady);
        setNotice(L"Instalação concluída. O jogo está pronto para abrir.", NoticeSuccess);
    } else {
        report_ = inspectPackageForLaunch(layout_);
        if (result->cancelled) {
            setNotice(L"Instalação cancelada. Os arquivos já extraídos foram mantidos.",
                      NoticeWarning);
        } else {
            setNotice(firstLine(result->message), NoticeError);
            MessageBoxW(hwnd_, result->message.c_str(), L"Instalação não concluída",
                        MB_OK | MB_ICONERROR);
        }
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

bool App::Impl::saveSettings() {
    std::wstring error;
    config_.settings() = settings_;
    if (!config_.save(layout_.configPath, error)) {
        setNotice(L"Não foi possível salvar as configurações: " + error, NoticeError);
        return false;
    }
    settings_ = config_.settings();
    return true;
}

void App::Impl::startGame() {
    if (gameRunning_ || uninstalling_) return;
    report_ = inspectPackageForLaunch(layout_);
    if (!report_.ready) {
        setNotice(L"O pacote precisa ser concluído antes de abrir o jogo.", NoticeError);
        refreshPackage();
        setPage(PageHome);
        return;
    }

    std::wstring error;
    layout_.ensureUserDirectories(error);

    PROCESS_INFORMATION process{};
    const DWORD startError =
        launchRuntime(layout_, settings_, diagnosticsMode_ || settings_.hangDiagnostics, process);
    if (startError != ERROR_SUCCESS) {
        const std::wstring message = L"Não foi possível abrir o jogo. Código Windows: " +
                                     std::to_wstring(startError) + L".\n" +
                                     windowsErrorMessage(startError);
        logError(message);
        MessageBoxW(hwnd_, message.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return;
    }
    CloseHandle(process.hThread);
    gameRunning_ = true;
    gamePid_ = process.dwProcessId;
    logInfo(L"Jogo iniciado, PID " + std::to_wstring(gamePid_));
    setNotice(L"Jogo aberto. Feche a janela do jogo para voltar ao launcher.", NoticeInfo);
    InvalidateRect(hwnd_, nullptr, FALSE);

    const HWND target = hwnd_;
    const DWORD pid = process.dwProcessId;
    HANDLE processHandle = process.hProcess;
    std::thread([target, pid, processHandle]() {
        nameGameWindow(pid);
        PostMessageW(target, WM_APP_GAME_WINDOW, 0, 0);
        WaitForSingleObject(processHandle, INFINITE);
        DWORD exitCode = 0;
        GetExitCodeProcess(processHandle, &exitCode);
        CloseHandle(processHandle);
        PostMessageW(target, WM_APP_GAME_EXITED, exitCode, 0);
    }).detach();
}

void App::Impl::bringGameToFront() {
    struct Finder {
        DWORD pid = 0;
        HWND window = nullptr;
    } finder{gamePid_};
    EnumWindows(
        [](HWND window, LPARAM data) -> BOOL {
            auto* finder = reinterpret_cast<Finder*>(data);
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            if (pid == finder->pid && IsWindowVisible(window)) {
                finder->window = window;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&finder));
    if (finder.window) {
        ShowWindow(finder.window, SW_RESTORE);
        SetForegroundWindow(finder.window);
    }
}

void App::Impl::handleGameExited(DWORD exitCode) {
    gameRunning_ = false;
    gamePid_ = 0;
    externalGameRunning_ = false;
    runtimeCheckError_.clear();
    refreshPackage();
    if (exitCode == 0 || exitCode == 0xFFFFFFFFu) {
        setNotice(L"O jogo foi fechado.", NoticeInfo);
    } else {
        setNotice(L"O jogo encerrou com código " + std::to_wstring(exitCode) +
                      L". Veja os logs em analysis\\.",
                  NoticeWarning);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::scrollHistory(int delta) {
    const float limit = std::max(0.0f, historyContent_ - historyViewport_);
    const float next = std::clamp(historyScroll_ + static_cast<float>(delta), 0.0f, limit);
    if (next == historyScroll_) return;
    historyScroll_ = next;
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::startUpdateCheck(bool manual) {
    // RecompLauncher installs every release itself: an update from here would replace files under it.
    if (underRecompLauncher()) {
        updateStatus_ = L"O RecompLauncher mantém este jogo atualizado.";
        if (manual) setPage(PageUpdates);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (updateChecking_) {
        if (manual) {
            setPage(PageUpdates);
            setUpdateModal(UpdateModalChecking);
        }
        return;
    }
    updateChecking_ = true;
    updateError_.clear();
    updateStatus_ = L"Consultando as versões publicadas no GitHub...";
    if (manual) {
        setPage(PageUpdates);
        setUpdateModal(UpdateModalChecking);
    }
    InvalidateRect(hwnd_, nullptr, FALSE);

    const HWND target = hwnd_;
    std::thread([target, manual]() {
        auto outcome = std::make_unique<UpdateOutcome>();
        std::wstring error;
        outcome->manual = manual;
        outcome->ok = fetchReleases(outcome->releases, error);
        outcome->error = error;
        if (outcome->ok) {
            outcome->hasUpdate = compareVersions(DISNEY_LAUNCHER_VERSION_STRING,
                                                 outcome->releases.front().tag) < 0;
        }
        PostMessageW(target, WM_APP_UPDATE_DONE, 0,
                     reinterpret_cast<LPARAM>(outcome.release()));
    }).detach();
}

void App::Impl::handleUpdateDone(std::unique_ptr<UpdateOutcome> outcome) {
    updateChecking_ = false;
    bool noUpdates = false;
    if (!outcome->ok) {
        if (outcome->error.find(L"Ainda não há versões publicadas") != std::wstring::npos) {
            updateStatus_ = L"Ainda não há versões publicadas no GitHub. "
                            L"Esta é a build local " DISNEY_LAUNCHER_VERSION_STRING L".";
            noUpdates = true;
        } else {
            updateStatus_ = L"Não foi possível verificar atualizações: " + outcome->error;
            logWarning(updateStatus_);
        }
    } else {
        // Only the newest published release is kept (for the download); the history list stays
        // the one shipped with this launcher.
        release_ = outcome->releases.front();
        updateHasNew_ = outcome->hasUpdate;
        noUpdates = !updateHasNew_;
        if (updateHasNew_) {
            updateStatus_ = L"Nova versão disponível: " + release_.tag + L".";
        } else {
            // release_.tag is the newest *published* tag, which can be older than what the
            // user has installed; naming it here read as if 0.5.0 were the newest build.
            updateStatus_ = L"Você está usando a versão mais recente (" +
                            std::wstring(DISNEY_LAUNCHER_VERSION_STRING) + L").";
        }
    }
    setUpdateModal(outcome->manual && noUpdates ? UpdateModalNoUpdates : UpdateModalNone);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

void App::Impl::startDownload() {
    if (downloading_) return;
    const std::wstring installerName = installerNameForTag(release_.tag);
    if (installerName.empty()) {
        updateError_ = L"A tag da atualização não produz um nome de instalador válido.";
        setNotice(updateError_, NoticeError);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    const ReleaseAsset* asset = nullptr;
    for (const ReleaseAsset& candidate : release_.assets) {
        if (candidate.name != installerName) continue;
        if (asset) {
            updateError_ = L"O release contém mais de um instalador oficial com o mesmo nome.";
            setNotice(updateError_, NoticeError);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
        asset = &candidate;
    }
    if (!asset) {
        updateError_ = L"O release não contém o instalador oficial esperado.";
        setNotice(updateError_, NoticeError);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    if (asset->size == 0 || asset->size > 512ULL * 1024 * 1024) {
        updateError_ = L"O tamanho do instalador informado pelo release é inválido.";
        setNotice(updateError_, NoticeError);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    const fs::path destination = fs::temp_directory_path() / installerName;
    downloading_ = true;
    downloadPercent_ = 0;
    updateError_.clear();
    downloadCancel_ = std::make_shared<CancelToken>();
    setNotice(L"Baixando o instalador da nova versão...", NoticeInfo);

    const HWND target = hwnd_;
    const std::wstring url = asset->downloadUrl;
    const std::wstring releaseTag = release_.tag;
    const uint64_t releaseSize = asset->size;
    auto cancel = downloadCancel_;
    std::thread([target, url, destination, cancel, releaseTag, installerName, releaseSize]() {
        auto outcome = std::make_unique<DownloadOutcome>();
        auto lastPercent = std::make_shared<std::atomic<int>>(-1);
        std::wstring error;
        outcome->ok = downloadReleaseAsset(
            url, destination, releaseTag, installerName, releaseSize, *cancel,
            [&](uint64_t done, uint64_t total) {
                const int percent = total ? static_cast<int>(done * 100 / total) : 0;
                const int previous = lastPercent->exchange(percent);
                if (percent != previous) {
                    PostMessageW(target, WM_APP_DOWNLOAD_PROGRESS, percent, 0);
                }
            },
            error);
        outcome->error = error;
        outcome->path = destination;
        PostMessageW(target, WM_APP_DOWNLOAD_DONE, 0,
                     reinterpret_cast<LPARAM>(outcome.release()));
    }).detach();
}

void App::Impl::handleDownloadDone(std::unique_ptr<DownloadOutcome> outcome) {
    downloading_ = false;
    downloadCancel_.reset();
    if (!outcome->ok) {
        updateError_ = outcome->error;
        setNotice(L"Falha no download: " + firstLine(outcome->error), NoticeError);
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    std::wstring signatureError;
    if (!verifyInstallerSignature(outcome->path, signatureError)) {
        updateError_ = signatureError;
        setNotice(L"Instalador recusado: " + firstLine(signatureError), NoticeError);
        logError(updateError_);
        DeleteFileW(outcome->path.c_str());
        InvalidateRect(hwnd_, nullptr, FALSE);
        return;
    }
    downloadedInstaller_ = outcome->path.wstring();
    setNotice(L"Download concluído e assinatura validada. O instalador foi salvo em " +
                  outcome->path.wstring(),
              NoticeSuccess);
    InvalidateRect(hwnd_, nullptr, FALSE);
    const int answer = MessageBoxW(
        hwnd_,
        (L"O instalador foi baixado e sua assinatura foi validada pelo Windows.\n\n" +
         outcome->path.wstring() +
         L"\n\nDeseja executá-lo agora? O launcher será fechado para a atualização.")
            .c_str(),
        kWindowTitle, MB_YESNO | MB_ICONQUESTION);
    if (answer == IDYES) {
        if (!verifyInstallerSignature(outcome->path, signatureError)) {
            updateError_ = signatureError;
            downloadedInstaller_.clear();
            setNotice(L"Instalador recusado: " + firstLine(signatureError), NoticeError);
            logError(updateError_);
            DeleteFileW(outcome->path.c_str());
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
        if (openPath(outcome->path)) DestroyWindow(hwnd_);
    }
}

bool App::Impl::openPath(const fs::path& path) {
    const std::wstring target = path.wstring();
    // Default verb with SEE_MASK_NOASYNC (the launcher thread may return to its
    // loop before the shell finishes). Measured on 07/12/2026: from a Low
    // integrity process the shell denies folders with ERROR_ACCESS_DENIED and a
    // child explorer.exe dies at start (0xC0000142), so there is no fallback
    // that works; at Medium integrity (a normal install) this call opens
    // folders, URLs and files.
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    info.hwnd = hwnd_;
    info.lpFile = target.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&info)) return true;
    const DWORD shellError = GetLastError();
    const DWORD rid = processIntegrityRid();
    const bool lowIntegrity = rid != 0 && rid < SECURITY_MANDATORY_MEDIUM_RID;
    logError(L"ShellExecuteEx falhou ao abrir " + target + L": " +
             windowsErrorMessage(shellError) + L" (integridade " + integrityName(rid) + L")");

    const bool copied = copyToClipboard(hwnd_, target);
    std::wstring message = L"Não foi possível abrir:\n" + target + L"\n\n" +
                           windowsErrorMessage(shellError);
    if (lowIntegrity) {
        message += L"\n\nO launcher está rodando com integridade baixa porque a pasta de onde "
                   L"ele foi aberto tem o rótulo de integridade baixa, e o Windows não deixa "
                   L"um processo assim abrir pastas. Isso não acontece numa instalação normal.";
    }
    if (copied) message += L"\n\nO caminho foi copiado para a área de transferência.";
    MessageBoxW(hwnd_, message.c_str(), kWindowTitle, MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    return false;
}

void App::Impl::openControls() {
    for (const fs::path& candidate :
         {layout_.exeDir / L"docs" / L"controles.md", layout_.dataRoot / L"docs" / L"controles.md"}) {
        if (fileExists(candidate)) {
            openPath(candidate);
            return;
        }
    }
    MessageBoxW(
        hwnd_,
        L"Teclado:\n"
        L"  Direção: WASD ou setas\n"
        L"  Confirmar: Espaço ou X\n"
        L"  Voltar: C\n"
        L"  Start / Select: Enter / Tab\n"
        L"  L1 / R1: Q / E\n"
        L"  L2 / R2: Shift esquerdo / direito\n\n"
        L"Controle Xbox: mapeamento por posição dos botões; o teclado continua ativo.\n"
        L"Consulte docs/controles.md no projeto para a tabela completa.",
        kWindowTitle, MB_OK | MB_ICONINFORMATION);
}

void App::Impl::refreshLogEdit() {
    if (!logEdit_) return;
    std::wstring text;
    text += L"=== LAUNCHER  ·  " + layout_.launcherLog().wstring() + L" ===\r\n";
    const std::wstring launcherText = readLogTail(layout_.launcherLog(), 128 * 1024, 500);
    text += launcherText.empty() ? L"(sem registros)\r\n" : launcherText;
    text += L"\r\n\r\n=== JOGO  ·  " + layout_.gameLog().wstring() + L" ===\r\n";
    const std::wstring gameText = readLogTail(layout_.gameLog(), 192 * 1024, 800);
    text += gameText.empty() ? L"(o log é criado ao iniciar o jogo)\r\n" : gameText;
    SetWindowTextW(logEdit_, text.c_str());
    const int length = GetWindowTextLengthW(logEdit_);
    SendMessageW(logEdit_, EM_SETSEL, length, length);
    SendMessageW(logEdit_, EM_SCROLLCARET, 0, 0);
}

void App::Impl::layoutLogEdit() {
    if (!logEdit_ || !hwnd_) return;
    RECT client{};
    GetClientRect(hwnd_, &client);
    const float width = (client.right - client.left) / scale_;
    const float height = (client.bottom - client.top) / scale_;
    // Same column as drawLogs: card at contentLeft(), edit inset by 22.
    const float top = contentTop();
    const float left = contentLeft();
    const float cardWidth = width - left - kContentMargin;
    const float cardHeight = height - top - 24;
    const int editX = static_cast<int>(S(left + 22));
    const int editY = static_cast<int>(S(top + 82));
    const int editW = static_cast<int>(S(cardWidth - 44));
    const int editH = static_cast<int>(S(cardHeight - 106));
    SetWindowPos(logEdit_, nullptr, editX, editY, std::max(10, editW), std::max(10, editH),
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

std::wstring App::Impl::diagnosticsText() const {
    std::ostringstream out;
    out << "Disney's Extreme Skate Adventure - diagnóstico do launcher\r\n";
    out << "Launcher " << DISNEY_LAUNCHER_VERSION_STRING_UTF8 << "\r\n";
    out << "Gerado em " << toUtf8(nowIso8601()) << "\r\n";
    out << "Modo: " << (layout_.portable ? "portátil" : "instalado") << "\r\n";
    out << "Dados: " << toUtf8(layout_.dataRoot.wstring()) << "\r\n";
    out << "Jogo: " << toUtf8(layout_.gameDir.wstring()) << "\r\n";
    out << "Runtime: " << toUtf8(layout_.runtimeExe().wstring()) << "\r\n";
    out << "Pacote pronto: " << (report_.ready ? "sim" : "não") << "\r\n";
    out << "Erros: " << report_.errorCount << "  Avisos: " << report_.warningCount << "\r\n";
    for (const CheckItem& item : report_.items) {
        out << "- [" << (item.status == CheckStatus::Ok        ? "OK"
                         : item.status == CheckStatus::Warning ? "AVISO"
                                                               : "ERRO")
            << "] " << toUtf8(item.label) << ": " << toUtf8(item.detail) << "\r\n";
    }
    out << "\r\nÚltimas linhas do launcher:\r\n";
    for (const std::wstring& line : Logger::instance().tail(60)) {
        out << toUtf8(line) << "\r\n";
    }
    return toWide(out.str());
}

void App::Impl::copyDiagnostics() {
    if (!copyToClipboard(hwnd_, diagnosticsText())) {
        logWarning(L"Não foi possível copiar o diagnóstico: " +
                   windowsErrorMessage(GetLastError()));
        setNotice(L"Não foi possível copiar o diagnóstico para a área de transferência.",
                  NoticeError);
        return;
    }
    setNotice(L"Diagnóstico copiado para a área de transferência.", NoticeSuccess);
}

void App::Impl::onAction(int action, int value) {
    if (uninstalling_) return;
    if (action != ActLanguageMenu) languageMenuOpen_ = false;
    switch (action) {
    case ActSelectIso: {
        wchar_t file[32768]{};
        if (!isoPath_.empty()) {
            wcsncpy_s(file, isoPath_.c_str(), _TRUNCATE);
        }
        OPENFILENAMEW dialog{};
        dialog.lStructSize = sizeof(dialog);
        dialog.hwndOwner = hwnd_;
        dialog.lpstrFilter =
            L"Imagem ISO de PlayStation 2 (*.iso)\0*.iso\0Todos os arquivos (*.*)\0*.*\0";
        dialog.lpstrFile = file;
        dialog.nMaxFile = static_cast<DWORD>(std::size(file));
        dialog.lpstrTitle = L"Selecione a imagem do disco original (NTSC-U)";
        dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY |
                       OFN_EXPLORER | OFN_ENABLESIZING | OFN_DONTADDTORECENT;
        if (GetOpenFileNameW(&dialog)) {
            isoPath_ = file;
            if (!validateSelectedIso()) {
                setNotice(L"A imagem selecionada não é uma ISO NTSC-U válida de SLUS_206.07.",
                          NoticeError);
                return;
            }
            std::wstring error;
            if (!layout_.ensureUserDirectories(error)) {
                isoValid_ = false;
                setNotice(L"Não foi possível preparar os dados do usuário: " + firstLine(error),
                          NoticeError);
                return;
            }
            settings_.lastIsoPath = isoPath_;
            if (!saveSettings()) return;
            setNotice(report_.ready
                          ? L"ISO validada e caminho salvo. O jogo já está instalado; "
                            L"desinstale em Configurações para reinstalar."
                          : L"ISO validada e caminho salvo. Clique em Instalar jogo para começar.",
                      NoticeSuccess);
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
        break;
    }
    case ActInstall:
        startInstall();
        break;
    case ActRefreshPackage:
        refreshPackage();
        break;
    case ActCancelInstall:
        if (installing_) {
            cancelInstall();
        } else {
            setPage(PageHome);
        }
        break;
    case ActRetryInstall:
        installFinished_ = false;
        startInstall();
        break;
    case ActBackHome:
        installFinished_ = false;
        setPage(report_.ready ? PageReady : PageHome);
        setNotice(L"", NoticeInfo);
        break;
    case ActPlay:
        startGame();
        break;
    case ActBringGame:
        bringGameToFront();
        break;
    case ActSettings:
        // The footer's Idioma shortcut (value 2) opens the Idioma tab; everything else starts at Vídeo.
        settingsTab_ = value == 2 ? SettingsTabLanguage : SettingsTabVideo;
        draft_ = settings_;
        runtimeCheckError_.clear();
        externalGameRunning_ = gameRunning_ || runtimeProcessRunning(layout_, runtimeCheckError_);
        setPage(PageSettings);
        break;
    case ActUninstall:
        startUninstall();
        break;
    case ActUpdates:
        setPage(PageUpdates);
        break;
    case ActLogs:
        setPage(PageLogs);
        break;
    case ActMods:
        setPage(PageMods);
        break;
    case ActModOn:
    case ActModOff: {
        // valem na hora (sem Salvar): o launcher grava a lista e o runtime a lê ao abrir o jogo
        const std::wstring id = kMods[std::clamp(value, 0, kModCount - 1)].id;
        settings_.mods = setModEnabled(settings_.mods, id, action == ActModOn);
        if (saveSettings())
            setNotice(action == ActModOn ? L"Mod ligado. Vale na próxima vez que o jogo abrir."
                                         : L"Mod desligado. Vale na próxima vez que o jogo abrir.",
                      NoticeSuccess);
        InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    }
    case ActOpenGameFolder:
        openPath(layout_.gameDir);
        break;
    case ActOpenSaves:
        openPath(layout_.savesDir);
        break;
    case ActOpenLogsFolder: {
        std::error_code ec;
        fs::create_directories(layout_.logsDir, ec);
        openPath(layout_.logsDir);
        break;
    }
    case ActBack:
        setPage(report_.ready ? PageReady : PageHome);
        break;
    case ActSaveSettings:
        settings_ = draft_;
        if (!saveSettings()) return;
        setNotice(L"Configurações salvas. Elas valem na próxima vez que o jogo abrir.",
                  NoticeSuccess);
        setPage(report_.ready ? PageReady : PageHome);
        break;
    case ActCancelSettings:
        draft_ = settings_;
        setPage(report_.ready ? PageReady : PageHome);
        break;
    case ActScale1: draft_.renderScale = 1; break;
    case ActScale2: draft_.renderScale = 2; break;
    case ActScale3: draft_.renderScale = 3; break;
    case ActScale4k60:
        draft_.renderScale = 6; // 640 x 6 = 3840 de largura
        draft_.fpsLimit = 60;
        draft_.widescreen = true;
        break;
    case ActGpu: draft_.gpuRenderer = true; break;
    case ActSoftware: draft_.gpuRenderer = false; break;
    case ActVblankOn: draft_.nativeVblank = true; break;
    case ActVblankOff: draft_.nativeVblank = false; break;
    case ActWindowed: draft_.windowMode = 0; break;
    case ActBorderless: draft_.windowMode = 1; break;
    case ActFullscreen: draft_.windowMode = 2; break;
    case ActFps30: draft_.fpsLimit = 30; break;
    case ActFps60: draft_.fpsLimit = 60; break;
    case ActWideOn: draft_.widescreen = true; break;
    case ActWideOff: draft_.widescreen = false; break;
    case ActTexturesOriginal: draft_.hdTextures = false; break;
    case ActTexturesHd: draft_.hdTextures = true; break;
    case ActDiagOn: draft_.hangDiagnostics = true; break;
    case ActDiagOff: draft_.hangDiagnostics = false; break;
    case ActPerfReportOn: draft_.performanceReport = true; break;
    case ActPerfReportOff: draft_.performanceReport = false; break;
    case ActUpdatesOn: draft_.checkUpdatesOnStart = true; break;
    case ActUpdatesOff: draft_.checkUpdatesOnStart = false; break;
    case ActSettingsTab:
        if (value >= 0 && value < SettingsTabCount) settingsTab_ = value;
        break;
    case ActLanguageMenu:
        languageMenuOpen_ = !languageMenuOpen_;
        break;
    case ActCloseOnPlayOn: draft_.closeLauncherOnPlay = true; break;
    case ActCloseOnPlayOff: draft_.closeLauncherOnPlay = false; break;
    case ActLanguage:
        if (value == 0) draft_.language.clear();
        else if (value <= static_cast<int>(availableLanguages().size()))
            draft_.language = availableLanguages()[value - 1].code;
        break;
    case ActCheckUpdates:
        startUpdateCheck(true);
        break;
    case ActOpenRelease:
        if (!release_.htmlUrl.empty()) openPath(release_.htmlUrl);
        break;
    case ActNavPlay:
        if (installing_) setPage(PageInstalling);
        else setPage(report_.ready ? PageReady : PageHome);
        break;
    case ActNavInstall:
        // A failed install keeps its page (Tentar novamente) until the player leaves with Voltar.
        setPage(installing_ || (installFinished_ && !installSucceeded_) ? PageInstalling
                                                                        : PageHome);
        break;
    case ActOpenRepository:
        openPath(L"https://github.com/" DISNEY_LAUNCHER_REPOSITORY_OWNER L"/"
                 DISNEY_LAUNCHER_REPOSITORY_NAME);
        break;
    case ActOpenHistoryRelease:
        if (value >= 0 && static_cast<size_t>(value) < history_.size() &&
            !history_[static_cast<size_t>(value)].htmlUrl.empty()) {
            openPath(history_[static_cast<size_t>(value)].htmlUrl);
        }
        break;
    case ActDownloadInstaller:
        startDownload();
        break;
    case ActOpenControls:
        openControls();
        break;
    case ActRetroAchievements:
        showRetroAchievementsDialog(hwnd_, instance_, dpi_);
        raAccount_ = ra::loadAccount(ra::configPath());
        InvalidateRect(hwnd_, nullptr, FALSE);
        break;
    case ActRefreshLogs:
        refreshLogEdit();
        break;
    case ActCopyDiagnostics:
        copyDiagnostics();
        break;
    case ActCloseUpdateModal:
        setUpdateModal(UpdateModalNone);
        break;
    case ActClose:
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        break;
    default:
        break;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

HWND App::window() const { return impl_->hwnd_; }

const wchar_t* App::className() { return kWindowClass; }

App& App::instance() {
    static App app;
    return app;
}

App::App() = default;
App::~App() = default;

bool App::initialize(HINSTANCE instance, bool diagnosticsMode) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    return impl_->initialize(instance, diagnosticsMode);
}

int App::run() { return impl_->run(); }

void App::shutdown() {
    if (impl_) impl_->destroyGraphics();
}

} // namespace ds
