#include "retroachievements_dialog.h"

#include "log.h"
#include "retroachievements.h"

#include <shellapi.h>
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")

#include <algorithm>
#include <memory>
#include <thread>

namespace ds {
namespace {

constexpr wchar_t kClass[] = L"HighSkyDisneySkateRetroAchievements";
constexpr UINT WM_RA_LOGIN_DONE = WM_APP + 41;

enum ControlId {
    IdTitle = 100,
    IdIntro,
    IdUserLabel,
    IdUser,
    IdPassLabel,
    IdPass,
    IdConnected,
    IdConnectedHint,
    IdHardcore,
    IdHardcoreHint,
    IdStatus,
    IdLeft,   // Criar conta no site | Sair da conta
    IdMiddle, // Ver conquistas no site (conectado)
    IdCancel, // Cancelar | Fechar
    IdOk,     // Entrar
};

enum StatusKind { StatusNone, StatusInfo, StatusError, StatusSuccess };

struct LoginResult {
    bool ok = false;
    ra::Account account;
    std::wstring error;
};

COLORREF rgb(uint32_t value) {
    return RGB((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
}

struct Dialog {
    HWND hwnd = nullptr;
    HINSTANCE instance = nullptr;
    float scale = 1.0f;
    fs::path path;
    ra::Account account;
    bool busy = false;
    bool done = false;
    bool changed = false;
    StatusKind statusKind = StatusNone;
    std::thread worker;

    HFONT titleFont = nullptr;
    HFONT bodyFont = nullptr;
    HFONT boldFont = nullptr;
    HFONT smallFont = nullptr;
    HBRUSH background = nullptr;
    HBRUSH field = nullptr;

    ~Dialog() {
        if (worker.joinable()) worker.join();
        for (HFONT font : {titleFont, bodyFont, boldFont, smallFont})
            if (font) DeleteObject(font);
        if (background) DeleteObject(background);
        if (field) DeleteObject(field);
    }

    int S(float value) const { return static_cast<int>(value * scale + 0.5f); }
    HWND item(int id) const { return GetDlgItem(hwnd, id); }

    HFONT font(float size, int weight) const {
        return CreateFontW(-S(size), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    }

    HWND add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, float x, float y,
             float w, float h, HFONT useFont) {
        HWND control = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y),
                                       S(w), S(h), hwnd,
                                       reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                       instance, nullptr);
        if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(useFont), FALSE);
        return control;
    }

    void create() {
        titleFont = font(17.0f, FW_BOLD);
        bodyFont = font(13.0f, FW_NORMAL);
        boldFont = font(13.0f, FW_BOLD);
        smallFont = font(11.5f, FW_NORMAL);
        background = CreateSolidBrush(rgb(0x111A2E));
        field = CreateSolidBrush(rgb(0x0B1324));

        const float w = 480.0f - 48.0f;
        add(L"STATIC", L"Conquistas da RetroAchievements", SS_LEFT, IdTitle, 24, 20, w, 26,
            titleFont);
        add(L"STATIC",
            L"Opcional. A RetroAchievements é um site gratuito de conquistas para jogos "
            L"clássicos. Para desbloquear e guardar conquistas enquanto joga, entre com a sua "
            L"conta do site. Sem conta conectada o jogo funciona normalmente, mas nenhuma "
            L"conquista é registrada.",
            SS_LEFT, IdIntro, 24, 54, w, 76, bodyFont);

        add(L"STATIC", L"Usuário da RetroAchievements", SS_LEFT, IdUserLabel, 24, 138, w, 18,
            boldFont);
        add(L"EDIT", account.username.c_str(), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, IdUser,
            24, 158, w, 26, bodyFont);
        add(L"STATIC", L"Senha", SS_LEFT, IdPassLabel, 24, 194, w, 18, boldFont);
        add(L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, IdPass, 24, 214,
            w, 26, bodyFont);
        SendMessageW(item(IdUser), EM_SETLIMITTEXT, 64, 0);
        SendMessageW(item(IdPass), EM_SETLIMITTEXT, 256, 0);

        add(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, IdConnected, 24, 150, w, 22, boldFont);
        add(L"STATIC",
            L"O jogo entra sozinho com esta conta e avisa na tela a cada conquista. "
            L"A senha não fica salva no computador.",
            SS_LEFT, IdConnectedHint, 24, 176, w, 40, smallFont);

        add(L"BUTTON", L"Modo hardcore", BS_AUTOCHECKBOX | WS_TABSTOP, IdHardcore, 24, 254, w,
            22, bodyFont);
        // Visual styles ignore WM_CTLCOLORSTATIC text colors on check boxes; unthemed it follows
        // the dark palette like the rest of the window.
        SetWindowTheme(item(IdHardcore), L"", L"");
        SendMessageW(item(IdHardcore), BM_SETCHECK, account.hardcore ? BST_CHECKED : BST_UNCHECKED,
                     0);
        add(L"STATIC",
            L"Conta no ranking hardcore do site. Vale a partir da próxima vez que o jogo abrir.",
            SS_LEFT, IdHardcoreHint, 44, 276, w - 20, 32, smallFont);

        add(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, IdStatus, 24, 314, w, 34, smallFont);

        add(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IdLeft, 24, 356, 150, 32, bodyFont);
        add(L"BUTTON", L"Ver conquistas no site", BS_PUSHBUTTON | WS_TABSTOP, IdMiddle, 182, 356,
            160, 32, bodyFont);
        add(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, IdCancel, 24 + w - 214, 356, 100, 32,
            bodyFont);
        add(L"BUTTON", L"Entrar", BS_DEFPUSHBUTTON | WS_TABSTOP, IdOk, 24 + w - 106, 356, 106, 32,
            bodyFont);
        refresh();
    }

    void show(int id, bool visible) { ShowWindow(item(id), visible ? SW_SHOW : SW_HIDE); }

    void refresh() {
        const bool connected = account.connected();
        for (int id : {IdUserLabel, IdUser, IdPassLabel, IdPass, IdOk}) show(id, !connected);
        for (int id : {IdConnected, IdConnectedHint, IdMiddle}) show(id, connected);
        SetWindowTextW(item(IdConnected), (L"Conectado como " + account.username).c_str());
        SetWindowTextW(item(IdLeft), connected ? L"Sair da conta" : L"Criar conta no site");
        SetWindowTextW(item(IdCancel), connected ? L"Fechar" : L"Cancelar");
        // Conectado, "Entrar" some e "Fechar" vai para a borda direita; senão ficaria por cima de
        // "Ver conquistas no site".
        const float cancelX = 24.0f + (480.0f - 48.0f) - (connected ? 100.0f : 214.0f);
        SetWindowPos(item(IdCancel), nullptr, S(cancelX), S(356), 0, 0,
                     SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        for (int id : {IdUser, IdPass, IdHardcore, IdLeft, IdMiddle, IdCancel, IdOk})
            EnableWindow(item(id), !busy);
        InvalidateRect(hwnd, nullptr, TRUE);
    }

    void setStatus(const std::wstring& text, StatusKind kind) {
        statusKind = kind;
        SetWindowTextW(item(IdStatus), text.c_str());
        InvalidateRect(item(IdStatus), nullptr, TRUE);
    }

    std::wstring text(int id) const {
        const int length = GetWindowTextLengthW(item(id));
        std::wstring value(static_cast<size_t>(std::max(length, 0)) + 1, L'\0');
        GetWindowTextW(item(id), value.data(), length + 1);
        value.resize(static_cast<size_t>(std::max(length, 0)));
        return value;
    }

    bool save(const std::wstring& doneMessage) {
        std::wstring error;
        if (!ra::saveAccount(path, account, error)) {
            setStatus(error, StatusError);
            logError(L"RetroAchievements: " + error);
            return false;
        }
        changed = true;
        if (!doneMessage.empty()) setStatus(doneMessage, StatusSuccess);
        return true;
    }

    void startLogin() {
        if (busy) return;
        const std::wstring user = trim(text(IdUser));
        std::wstring password = text(IdPass);
        if (user.empty() || password.empty()) {
            setStatus(L"Preencha o usuário e a senha da sua conta da RetroAchievements.",
                      StatusError);
            SetFocus(item(user.empty() ? IdUser : IdPass));
            SecureZeroMemory(password.data(), password.size() * sizeof(wchar_t));
            return;
        }
        busy = true;
        setStatus(L"Conectando à RetroAchievements...", StatusInfo);
        refresh();
        HWND target = hwnd;
        worker = std::thread([target, user, password]() mutable {
            auto result = std::make_unique<LoginResult>();
            result->ok = ra::login(user, password, result->account, result->error);
            SecureZeroMemory(password.data(), password.size() * sizeof(wchar_t));
            if (PostMessageW(target, WM_RA_LOGIN_DONE, 0, reinterpret_cast<LPARAM>(result.get())))
                result.release();
        });
        SecureZeroMemory(password.data(), password.size() * sizeof(wchar_t));
    }

    void loginDone(std::unique_ptr<LoginResult> result) {
        if (worker.joinable()) worker.join();
        busy = false;
        if (!result->ok) {
            logWarning(L"RetroAchievements: login recusado: " + result->error);
            setStatus(result->error, StatusError);
            refresh();
            SetFocus(item(IdPass));
            return;
        }
        account.username = result->account.username;
        account.token = result->account.token;
        account.hardcore = SendMessageW(item(IdHardcore), BM_GETCHECK, 0, 0) == BST_CHECKED;
        SetWindowTextW(item(IdPass), L"");
        if (save(L"Pronto! As conquistas vão ser registradas quando você jogar."))
            logInfo(L"RetroAchievements: conectado como " + account.username);
        else
            account.token.clear();
        refresh();
    }

    void openUrl(const wchar_t* url) {
        ShellExecuteW(hwnd, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
    }

    void command(int id, int code) {
        if (busy) return;
        switch (id) {
        case IdOk:
            startLogin();
            break;
        case IdLeft:
            if (account.connected()) {
                account.token.clear();
                if (save(L"Conta desconectada. O jogo abre sem conquistas até você entrar de novo."))
                    logInfo(L"RetroAchievements: conta desconectada.");
                refresh();
                SetFocus(item(IdPass));
            } else {
                openUrl(ra::kSiteUrl);
            }
            break;
        case IdMiddle:
            openUrl(ra::kGameUrl);
            break;
        case IdHardcore:
            if (code == BN_CLICKED && account.connected()) {
                account.hardcore =
                    SendMessageW(item(IdHardcore), BM_GETCHECK, 0, 0) == BST_CHECKED;
                save(account.hardcore ? L"Modo hardcore ligado." : L"Modo hardcore desligado.");
            }
            break;
        case IdCancel:
            close();
            break;
        default:
            break;
        }
    }

    void close() {
        if (busy) return;
        done = true;
        DestroyWindow(hwnd);
    }

    LRESULT colors(HDC dc, HWND control, bool edit) {
        if (edit) {
            SetTextColor(dc, rgb(0xF2F5FF));
            SetBkColor(dc, rgb(0x0B1324));
            return reinterpret_cast<LRESULT>(field);
        }
        uint32_t color = 0xC8D3EC;
        switch (GetDlgCtrlID(control)) {
        case IdTitle:
        case IdConnected:
        case IdUserLabel:
        case IdPassLabel:
        case IdHardcore: color = 0xF2F5FF; break;
        case IdConnectedHint:
        case IdHardcoreHint: color = 0x94A2C4; break;
        case IdStatus:
            color = statusKind == StatusError     ? 0xFF6B6B
                    : statusKind == StatusSuccess ? 0x45D483
                                                  : 0xFFB25A;
            break;
        default: break;
        }
        SetTextColor(dc, rgb(color));
        SetBkColor(dc, rgb(0x111A2E));
        return reinterpret_cast<LRESULT>(background);
    }
};

LRESULT CALLBACK dialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* dialog = reinterpret_cast<Dialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        dialog = static_cast<Dialog*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        dialog->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(dialog));
    }
    if (!dialog) return DefWindowProcW(hwnd, message, wParam, lParam);

    switch (message) {
    case WM_CREATE:
        dialog->create();
        return 0;
    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(hwnd, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, dialog->background);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        return dialog->colors(reinterpret_cast<HDC>(wParam), reinterpret_cast<HWND>(lParam),
                              false);
    case WM_CTLCOLOREDIT:
        return dialog->colors(reinterpret_cast<HDC>(wParam), reinterpret_cast<HWND>(lParam), true);
    case WM_COMMAND:
        dialog->command(LOWORD(wParam), HIWORD(wParam));
        return 0;
    case WM_RA_LOGIN_DONE:
        dialog->loginDone(std::unique_ptr<LoginResult>(reinterpret_cast<LoginResult*>(lParam)));
        return 0;
    case WM_CLOSE:
        dialog->close();
        return 0;
    case WM_DESTROY:
        dialog->done = true;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

} // namespace

bool showRetroAchievementsDialog(HWND owner, HINSTANCE instance, UINT dpi) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = dialogProc;
        windowClass.hInstance = instance;
        windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        windowClass.hIcon = reinterpret_cast<HICON>(SendMessageW(owner, WM_GETICON, ICON_BIG, 0));
        windowClass.lpszClassName = kClass;
        if (!RegisterClassExW(&windowClass)) return false;
        registered = true;
    }

    auto dialog = std::make_unique<Dialog>();
    dialog->instance = instance;
    dialog->scale = static_cast<float>(dpi == 0 ? 96 : dpi) / 96.0f;
    dialog->path = ra::configPath();
    dialog->account = ra::loadAccount(dialog->path);

    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT size{0, 0, dialog->S(480), dialog->S(408)};
    AdjustWindowRectEx(&size, style, FALSE, WS_EX_DLGMODALFRAME);
    const int width = size.right - size.left;
    const int height = size.bottom - size.top;
    RECT ownerRect{};
    GetWindowRect(owner, &ownerRect);
    const int x = ownerRect.left + ((ownerRect.right - ownerRect.left) - width) / 2;
    const int y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - height) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, kClass, L"Conquistas — RetroAchievements",
                                style, x, y, width, height, owner, nullptr, instance,
                                dialog.get());
    if (!hwnd) return false;

    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetFocus(GetDlgItem(hwnd, dialog->account.connected() ? IdCancel : IdUser));

    MSG msg{};
    bool quit = false;
    while (!dialog->done) {
        const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got == 0) {
            quit = true;
            break;
        }
        if (got < 0) break;
        if (msg.message == WM_KEYDOWN && (msg.hwnd == hwnd || IsChild(hwnd, msg.hwnd))) {
            if (msg.wParam == VK_ESCAPE) {
                dialog->close();
                continue;
            }
            if (msg.wParam == VK_RETURN) {
                const int focused = GetDlgCtrlID(GetFocus());
                if (focused == IdLeft || focused == IdMiddle || focused == IdCancel) {
                    dialog->command(focused, BN_CLICKED);
                } else if (!dialog->account.connected()) {
                    dialog->command(IdOk, BN_CLICKED);
                } else {
                    dialog->close();
                }
                continue;
            }
        }
        if (IsDialogMessageW(hwnd, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(owner, TRUE);
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    SetForegroundWindow(owner);
    if (quit) PostQuitMessage(static_cast<int>(msg.wParam));
    return dialog->changed;
}

} // namespace ds
