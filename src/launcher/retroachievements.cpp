#include "retroachievements.h"
#include "layout.h"

#include "json.h"
#include "version.h"

#include <winhttp.h>

#include <algorithm>
#include <cwchar>
#include <fstream>

namespace ds::ra {
namespace {

constexpr wchar_t kSection[] = L"RetroAchievements";
constexpr wchar_t kHost[] = L"retroachievements.org";
constexpr wchar_t kPath[] = L"/dorequest.php";
constexpr wchar_t kUserAgent[] =
    L"DisneysExtremeSkateAdventurePort/" DISNEY_LAUNCHER_VERSION_STRING L" (Windows) DisneySkateLauncher";

struct Handle {
    HINTERNET value = nullptr;
    ~Handle() {
        if (value) WinHttpCloseHandle(value);
    }
};

std::wstring readKey(const fs::path& path, const wchar_t* key) {
    wchar_t buffer[512]{};
    GetPrivateProfileStringW(kSection, key, L"", buffer, 512, path.c_str());
    return trim(buffer);
}

// The *PrivateProfileStringW APIs keep the file in UTF-16 only when it already starts with a
// UTF-16 BOM; otherwise they write ANSI and lose non-ASCII user names.
bool ensureUnicodeFile(const fs::path& path, std::wstring& error) {
    if (fileExists(path)) return true;
    if (!ensureDirectory(path.parent_path(), error)) return false;
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        error = L"Não foi possível criar " + path.wstring();
        return false;
    }
    const std::wstring text =
        L"\xFEFF"
        L"; RetroAchievements - Disney's Extreme Skate Adventure (port de PC)\r\n"
        L"; Gerado pelo launcher. Para entrar ou sair da conta use o quadro Conquistas do launcher;\r\n"
        L"; a senha nunca e gravada aqui, so o token devolvido pelo servidor.\r\n"
        L"[RetroAchievements]\r\n";
    out.write(reinterpret_cast<const char*>(text.data()),
              static_cast<std::streamsize>(text.size() * sizeof(wchar_t)));
    return static_cast<bool>(out);
}

void appendEncoded(std::string& out, std::string_view text) {
    static const char hex[] = "0123456789ABCDEF";
    for (const unsigned char ch : text) {
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~') {
            out.push_back(static_cast<char>(ch));
        } else {
            out.push_back('%');
            out.push_back(hex[ch >> 4]);
            out.push_back(hex[ch & 0x0F]);
        }
    }
}

} // namespace

fs::path configPath() {
    wchar_t buffer[32768]{};
    const DWORD length = GetEnvironmentVariableW(L"DISNEY_RA_CONFIG", buffer, 32768);
    if (length > 0 && length < 32768) return fs::path(buffer);
    if (const fs::path data = recompLauncherData(); !data.empty()) return data / L"retroachievements.ini";
    return localAppDataDirectory() / L"HighSky" / L"DisneysExtremeSkateAdventure" /
           L"retroachievements.ini";
}

Account loadAccount(const fs::path& path) {
    Account account;
    if (!fileExists(path)) return account;
    account.username = readKey(path, L"username");
    account.token = readKey(path, L"token");
    const std::wstring hardcore = readKey(path, L"hardcore");
    account.hardcore = hardcore == L"1" || iequals(hardcore, L"true") || iequals(hardcore, L"sim");
    return account;
}

bool saveAccount(const fs::path& path, const Account& account, std::wstring& error) {
    error.clear();
    if (!ensureUnicodeFile(path, error)) return false;
    const bool ok =
        WritePrivateProfileStringW(kSection, L"enabled", L"1", path.c_str()) &&
        WritePrivateProfileStringW(kSection, L"username", account.username.c_str(), path.c_str()) &&
        WritePrivateProfileStringW(kSection, L"token", account.token.c_str(), path.c_str()) &&
        WritePrivateProfileStringW(kSection, L"hardcore", account.hardcore ? L"1" : L"0",
                                   path.c_str());
    // Builds before the launcher login accepted a password typed into this file.
    WritePrivateProfileStringW(kSection, L"password", nullptr, path.c_str());
    if (!ok) {
        error = L"Não foi possível gravar " + path.wstring() + L": " +
                windowsErrorMessage(GetLastError());
        return false;
    }
    return true;
}

std::string loginRequestBody(std::wstring_view username, std::wstring_view password) {
    std::string body = "r=login2&u=";
    appendEncoded(body, toUtf8(username));
    body += "&p=";
    appendEncoded(body, toUtf8(password));
    return body;
}

bool parseLoginResponse(std::string_view body, Account& account, std::wstring& error) {
    error.clear();
    std::string parseError;
    const auto json = Json::parse(body, &parseError);
    if (!json || !json->isObject()) {
        error = L"Resposta inesperada do servidor da RetroAchievements.";
        return false;
    }
    if (!json->boolOr("Success", false)) {
        const std::string code = json->stringOr("Code");
        const std::string message = json->stringOr("Error");
        if (code == "invalid_credentials") {
            error = L"Usuário ou senha incorretos.";
        } else if (code == "access_denied" || code == "banned") {
            error = L"A RetroAchievements recusou o acesso desta conta.";
        } else if (!message.empty()) {
            error = L"A RetroAchievements recusou o login: " + toWideLenient(message);
        } else {
            error = L"A RetroAchievements recusou o login.";
        }
        return false;
    }
    const std::string user = json->stringOr("User");
    const std::string token = json->stringOr("Token");
    if (user.empty() || token.empty()) {
        error = L"O servidor da RetroAchievements não devolveu o token da conta.";
        return false;
    }
    account.username = toWideLenient(user);
    account.token = toWideLenient(token);
    return true;
}

bool login(std::wstring_view username, std::wstring_view password, Account& account,
           std::wstring& error) {
    error.clear();
    Handle session;
    session.value = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.value) {
        error = L"Não foi possível iniciar o WinHTTP: " + windowsErrorMessage(GetLastError());
        return false;
    }
    DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
    protocols |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
    if (!WinHttpSetOption(session.value, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols,
                          sizeof(protocols))) {
        protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(session.value, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols,
                         sizeof(protocols));
    }
    WinHttpSetTimeouts(session.value, 8000, 8000, 15000, 15000);

    Handle connection;
    connection.value = WinHttpConnect(session.value, kHost, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection.value) {
        error = L"Não foi possível conectar à RetroAchievements: " +
                windowsErrorMessage(GetLastError());
        return false;
    }
    Handle request;
    request.value = WinHttpOpenRequest(connection.value, L"POST", kPath, nullptr,
                                       WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       WINHTTP_FLAG_SECURE);
    if (!request.value) {
        error = L"Não foi possível montar o pedido de login.";
        return false;
    }
    std::string body = loginRequestBody(username, password);
    const wchar_t headers[] = L"Content-Type: application/x-www-form-urlencoded\r\n";
    const bool sent =
        WinHttpSendRequest(request.value, headers, static_cast<DWORD>(-1), body.data(),
                           static_cast<DWORD>(body.size()), static_cast<DWORD>(body.size()), 0) &&
        WinHttpReceiveResponse(request.value, nullptr);
    // The body carries the password; wipe it as soon as WinHTTP is done with it.
    SecureZeroMemory(body.data(), body.size());
    if (!sent) {
        error = L"Sem resposta da RetroAchievements. Confira a internet e tente de novo (" +
                windowsErrorMessage(GetLastError()) + L").";
        return false;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize,
                        WINHTTP_NO_HEADER_INDEX);
    std::string response;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.value, &available) || available == 0) break;
        const size_t old = response.size();
        response.resize(old + available);
        DWORD read = 0;
        if (!WinHttpReadData(request.value, response.data() + old, available, &read)) break;
        response.resize(old + read);
        if (response.size() > 256 * 1024) break;
    }
    // Wrong credentials come back as HTTP 401 with a JSON body; read it before the status.
    if (parseLoginResponse(response, account, error)) return true;
    if (status != 200 && error == L"Resposta inesperada do servidor da RetroAchievements.") {
        error = L"O servidor da RetroAchievements respondeu HTTP " + std::to_wstring(status) +
                L". Tente de novo mais tarde.";
    }
    return false;
}

} // namespace ds::ra
