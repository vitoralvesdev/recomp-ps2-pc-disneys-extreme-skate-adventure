// RetroAchievements - veja src/host/retroachievements.h e docs/retroachievements.md.
//
// Inclui <windows.h>/<winhttp.h>; compila sem o PCH do runtime (conflitos de nomes com raylib).
#include "retroachievements.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>

#include "rc_client.h"
#include "rc_error.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <iterator>
#include <mutex>
#include <thread>

#if defined(_MSC_VER)
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#endif

namespace DisneyCheevos {
namespace {

// Mapa de memoria de PS2 do rcheevos (console 21): RDRAM em 0x00000000 e scratchpad logo depois.
constexpr uint32_t kRdramSize = 0x02000000u;
constexpr uint32_t kScratchpadBase = 0x02000000u;
constexpr uint32_t kScratchpadSize = 0x4000u;
constexpr const char* kDefaultBootName = "SLUS_206.07";

uint8_t* g_rdram = nullptr;
uint8_t* g_scratchpad = nullptr;
std::atomic<rc_client_t*> g_client{nullptr};
std::filesystem::path g_configPath;
std::string g_gameHash;
std::atomic<int64_t> g_lastFrameMs{0};
int64_t g_lastIdleMs = 0;

std::mutex g_notifyMutex;
std::deque<Notification> g_notifications;

int64_t nowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void notify(std::string title, std::string detail = {}, float seconds = 5.0f)
{
    std::fprintf(stderr, "[cheevos] %s%s%s\n", title.c_str(), detail.empty() ? "" : " - ", detail.c_str());
    std::lock_guard<std::mutex> lock(g_notifyMutex);
    if (g_notifications.size() >= 32u)
        g_notifications.pop_front();
    g_notifications.push_back(Notification{std::move(title), std::move(detail), seconds});
}

std::string toUtf8(const std::wstring& text)
{
    if (text.empty())
        return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(std::max(size, 0)), '\0');
    if (size > 0)
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring toWide(const std::string& text)
{
    if (text.empty())
        return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(std::max(size, 0)), L'\0');
    if (size > 0)
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

// ---------------------------------------------------------------------------
// Configuracao (INI em UTF-16 para que as APIs *PrivateProfile*W preservem acentos).

std::filesystem::path resolveConfigPath()
{
    if (const wchar_t* overridePath = _wgetenv(L"DISNEY_RA_CONFIG"); overridePath && *overridePath)
        return std::filesystem::path(overridePath);
    if (const wchar_t* local = _wgetenv(L"LOCALAPPDATA"); local && *local)
        return std::filesystem::path(local) / L"HighSky" / L"DisneysExtremeSkateAdventure" / L"retroachievements.ini";
    return {};
}

void writeTemplate(const std::filesystem::path& path)
{
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary);
    if (!out)
        return;
    const std::wstring text =
        L"\xFEFF"
        L"; RetroAchievements - Disney's Extreme Skate Adventure (port de PC)\r\n"
        L"; Preencha username e password e abra o jogo. No primeiro login o runtime troca a senha\r\n"
        L"; por um token da RetroAchievements e apaga a senha deste arquivo.\r\n"
        L"; hardcore=1 liga o modo hardcore (desligado por padrao).\r\n"
        L"[RetroAchievements]\r\n"
        L"enabled=1\r\n"
        L"username=\r\n"
        L"password=\r\n"
        L"token=\r\n"
        L"hardcore=0\r\n";
    out.write(reinterpret_cast<const char*>(text.data()), static_cast<std::streamsize>(text.size() * sizeof(wchar_t)));
}

std::wstring readKey(const wchar_t* key, const wchar_t* fallback = L"")
{
    wchar_t buffer[512]{};
    GetPrivateProfileStringW(L"RetroAchievements", key, fallback, buffer, 512, g_configPath.c_str());
    std::wstring value(buffer);
    const auto first = value.find_first_not_of(L" \t");
    const auto last = value.find_last_not_of(L" \t");
    return first == std::wstring::npos ? std::wstring() : value.substr(first, last - first + 1);
}

void writeKey(const wchar_t* key, const wchar_t* value)
{
    WritePrivateProfileStringW(L"RetroAchievements", key, value, g_configPath.c_str());
}

bool readFlag(const wchar_t* key, bool fallback)
{
    const std::wstring value = readKey(key, fallback ? L"1" : L"0");
    return value == L"1" || _wcsicmp(value.c_str(), L"true") == 0 || _wcsicmp(value.c_str(), L"sim") == 0;
}

// ---------------------------------------------------------------------------
// HTTP: uma fila servida por uma thread com WinHTTP. O rc_client chama o callback de volta
// a partir dessa thread; a biblioteca protege o proprio estado com mutex.

struct HttpJob
{
    std::string url;
    std::string postData;
    std::string contentType;
    rc_client_server_callback_t callback = nullptr;
    void* callbackData = nullptr;
};

std::mutex g_httpMutex;
std::condition_variable g_httpWake;
std::deque<HttpJob> g_httpJobs;
std::thread g_httpThread;
bool g_httpStopping = false;
std::wstring g_userAgent;

struct WinHttpHandle
{
    HINTERNET handle = nullptr;
    ~WinHttpHandle()
    {
        if (handle)
            WinHttpCloseHandle(handle);
    }
};

// Devolve o status HTTP, ou um RC_API_SERVER_RESPONSE_* negativo em falha de rede.
int performRequest(const HttpJob& job, std::string& body)
{
    const std::wstring url = toWide(job.url);
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    wchar_t host[256]{};
    wchar_t path[2048]{};
    parts.lpszHostName = host;
    parts.dwHostNameLength = static_cast<DWORD>(std::size(host));
    parts.lpszUrlPath = path;
    parts.dwUrlPathLength = static_cast<DWORD>(std::size(path));
    wchar_t extra[4096]{};
    parts.lpszExtraInfo = extra;
    parts.dwExtraInfoLength = static_cast<DWORD>(std::size(extra));
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts))
    {
        body = "URL invalida";
        return RC_API_SERVER_RESPONSE_CLIENT_ERROR;
    }

    WinHttpHandle session{WinHttpOpen(g_userAgent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (!session.handle)
    {
        body = "WinHttpOpen falhou";
        return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    }
    WinHttpSetTimeouts(session.handle, 10000, 10000, 15000, 15000);
    WinHttpHandle connection{WinHttpConnect(session.handle, host, parts.nPort, 0)};
    if (!connection.handle)
    {
        body = "WinHttpConnect falhou";
        return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    }

    const bool post = !job.postData.empty();
    const std::wstring object = std::wstring(path) + extra;
    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0u;
    WinHttpHandle request{WinHttpOpenRequest(connection.handle, post ? L"POST" : L"GET", object.c_str(), nullptr,
                                             WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags)};
    if (!request.handle)
    {
        body = "WinHttpOpenRequest falhou";
        return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    }

    std::wstring headers;
    if (post)
        headers = L"Content-Type: " +
                  toWide(job.contentType.empty() ? std::string("application/x-www-form-urlencoded") : job.contentType) +
                  L"\r\n";
    const BOOL sent = WinHttpSendRequest(request.handle,
                                         headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
                                         headers.empty() ? 0u : static_cast<DWORD>(-1L),
                                         post ? const_cast<char*>(job.postData.data()) : WINHTTP_NO_REQUEST_DATA,
                                         static_cast<DWORD>(job.postData.size()),
                                         static_cast<DWORD>(job.postData.size()), 0);
    if (!sent || !WinHttpReceiveResponse(request.handle, nullptr))
    {
        body = "sem conexao com o servidor";
        return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    }

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    WinHttpQueryHeaders(request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);

    body.clear();
    for (;;)
    {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.handle, &available))
        {
            body = "resposta interrompida";
            return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
        }
        if (available == 0)
            break;
        const size_t oldSize = body.size();
        body.resize(oldSize + available);
        DWORD read = 0;
        if (!WinHttpReadData(request.handle, body.data() + oldSize, available, &read))
        {
            body = "resposta interrompida";
            return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
        }
        body.resize(oldSize + read);
    }
    return static_cast<int>(status);
}

void httpWorker()
{
    for (;;)
    {
        HttpJob job;
        {
            std::unique_lock<std::mutex> lock(g_httpMutex);
            g_httpWake.wait(lock, [] { return g_httpStopping || !g_httpJobs.empty(); });
            if (g_httpStopping)
                return;
            job = std::move(g_httpJobs.front());
            g_httpJobs.pop_front();
        }
        std::string body;
        const int status = performRequest(job, body);
        rc_api_server_response_t response{};
        response.body = body.c_str();
        response.body_length = body.size();
        response.http_status_code = status;
        job.callback(&response, job.callbackData);
    }
}

void RC_CCONV serverCall(const rc_api_request_t* request, rc_client_server_callback_t callback, void* callbackData,
                         rc_client_t*)
{
    HttpJob job;
    job.url = request->url ? request->url : "";
    job.postData = request->post_data ? request->post_data : "";
    job.contentType = request->content_type ? request->content_type : "";
    job.callback = callback;
    job.callbackData = callbackData;
    {
        std::lock_guard<std::mutex> lock(g_httpMutex);
        if (g_httpStopping)
            return;
        g_httpJobs.push_back(std::move(job));
    }
    g_httpWake.notify_one();
}

// ---------------------------------------------------------------------------
// Memoria do guest. Chamado dentro de rc_client_do_frame (thread executora do EE).

uint32_t RC_CCONV readMemory(uint32_t address, uint8_t* buffer, uint32_t numBytes, rc_client_t*)
{
    uint32_t done = 0;
    while (done < numBytes)
    {
        const uint32_t at = address + done;
        if (at < address)
            break; // overflow de 32 bits
        const uint32_t left = numBytes - done;
        if (at < kRdramSize && g_rdram)
        {
            const uint32_t chunk = std::min(left, kRdramSize - at);
            std::memcpy(buffer + done, g_rdram + at, chunk);
            done += chunk;
        }
        else if (at >= kScratchpadBase && at < kScratchpadBase + kScratchpadSize && g_scratchpad)
        {
            const uint32_t offset = at - kScratchpadBase;
            const uint32_t chunk = std::min(left, kScratchpadSize - offset);
            std::memcpy(buffer + done, g_scratchpad + offset, chunk);
            done += chunk;
        }
        else
        {
            break;
        }
    }
    return done;
}

void RC_CCONV logMessage(const char* message, const rc_client_t*)
{
    std::fprintf(stderr, "[cheevos] rcheevos: %s\n", message ? message : "");
}

// ---------------------------------------------------------------------------
// Eventos e fluxo login -> carregar jogo.

std::string pointsText(uint32_t points)
{
    return std::to_string(points) + (points == 1u ? " ponto" : " pontos");
}

void RC_CCONV handleEvent(const rc_client_event_t* event, rc_client_t* client)
{
    switch (event->type)
    {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
        if (const rc_client_achievement_t* a = event->achievement)
            notify(std::string("Conquista desbloqueada: ") + (a->title ? a->title : ""),
                   std::string(a->description ? a->description : "") + " (" + pointsText(a->points) + ")", 6.0f);
        break;
    case RC_CLIENT_EVENT_GAME_COMPLETED:
    {
        const rc_client_game_t* game = rc_client_get_game_info(client);
        notify(rc_client_get_hardcore_enabled(client) ? "Jogo dominado!" : "Jogo concluido!",
               game && game->title ? game->title : "", 8.0f);
        break;
    }
    case RC_CLIENT_EVENT_LEADERBOARD_STARTED:
        if (event->leaderboard)
            notify(std::string("Placar iniciado: ") + (event->leaderboard->title ? event->leaderboard->title : ""),
                   event->leaderboard->description ? event->leaderboard->description : "", 3.0f);
        break;
    case RC_CLIENT_EVENT_LEADERBOARD_FAILED:
        if (event->leaderboard)
            notify(std::string("Placar cancelado: ") + (event->leaderboard->title ? event->leaderboard->title : ""), {}, 3.0f);
        break;
    case RC_CLIENT_EVENT_LEADERBOARD_SUBMITTED:
        if (event->leaderboard)
            notify(std::string("Placar enviado: ") + (event->leaderboard->title ? event->leaderboard->title : ""),
                   event->leaderboard->tracker_value ? event->leaderboard->tracker_value : "", 4.0f);
        break;
    case RC_CLIENT_EVENT_SERVER_ERROR:
        if (event->server_error)
            notify("Erro do servidor RetroAchievements",
                   event->server_error->error_message ? event->server_error->error_message : "");
        break;
    case RC_CLIENT_EVENT_DISCONNECTED:
        notify("RetroAchievements desconectado", "Os desbloqueios serao reenviados quando a conexao voltar.");
        break;
    case RC_CLIENT_EVENT_RECONNECTED:
        notify("RetroAchievements reconectado", "Desbloqueios pendentes enviados.");
        break;
    case RC_CLIENT_EVENT_RESET:
        // So acontece se o hardcore for ligado com o jogo em andamento; o modo e fixado antes do
        // login, entao nao ha reset a fazer.
        std::fprintf(stderr, "[cheevos] pedido de reset ignorado\n");
        break;
    default:
        break;
    }
}

void RC_CCONV onGameLoaded(int result, const char* errorMessage, rc_client_t* client, void*)
{
    if (result != RC_OK)
    {
        notify("RetroAchievements: jogo nao identificado",
               std::string(errorMessage ? errorMessage : rc_error_str(result)) + " (hash " + g_gameHash + ")", 8.0f);
        return;
    }
    const rc_client_game_t* game = rc_client_get_game_info(client);
    rc_client_user_game_summary_t summary{};
    rc_client_get_user_game_summary(client, &summary);
    std::string detail = std::to_string(summary.num_unlocked_achievements) + " de " +
                         std::to_string(summary.num_core_achievements) + " conquistas, " +
                         std::to_string(summary.points_unlocked) + "/" + std::to_string(summary.points_core) +
                         " pontos";
    detail += rc_client_get_hardcore_enabled(client) ? " - modo hardcore" : " - modo softcore";
    notify(game && game->title ? game->title : "Jogo carregado", detail, 7.0f);
}

void RC_CCONV onLogin(int result, const char* errorMessage, rc_client_t* client, void* userdata)
{
    const bool usedPassword = userdata != nullptr;
    if (result != RC_OK)
    {
        if (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN)
            writeKey(L"token", L"");
        notify("RetroAchievements: falha no login", errorMessage ? errorMessage : rc_error_str(result), 8.0f);
        return;
    }

    const rc_client_user_t* user = rc_client_get_user_info(client);
    if (usedPassword && user && user->token && *user->token)
    {
        // Guarda o token e apaga a senha: o arquivo nao fica com a senha em texto.
        writeKey(L"token", toWide(user->token).c_str());
        writeKey(L"password", nullptr);
    }
    const std::string name = user && user->display_name ? user->display_name : (user && user->username ? user->username : "");
    notify("Conectado ao RetroAchievements", name + (user ? " - " + pointsText(rc_client_get_hardcore_enabled(client) ? user->score : user->score_softcore) : ""));
    rc_client_begin_load_game(client, g_gameHash.c_str(), onGameLoaded, nullptr);
}

std::string bootNameFor(const std::filesystem::path& elfPath)
{
    // Preferir o BOOT2 do SYSTEM.CNF quando ele estiver ao lado do ELF; a instalacao padrao
    // so extrai o SLUS_206.07, cujo nome e o mesmo do BOOT2 do disco (cdrom0:\SLUS_206.07;1).
    std::ifstream cnf(elfPath.parent_path() / "SYSTEM.CNF", std::ios::binary);
    std::string line;
    while (cnf && std::getline(cnf, line))
    {
        size_t p = line.find_first_not_of(" \t");
        if (p == std::string::npos || line.compare(p, 5, "BOOT2") != 0)
            continue;
        p = line.find('=', p);
        if (p == std::string::npos)
            break;
        p = line.find_first_not_of(" \t", p + 1);
        if (p == std::string::npos)
            break;
        if (_strnicmp(line.c_str() + p, "cdrom0:", 7) == 0)
            p += 7;
        while (p < line.size() && line[p] == '\\')
            ++p;
        size_t end = p;
        while (end < line.size() && line[end] != ';' && line[end] != ' ' && line[end] != '\t' && line[end] != '\r')
            ++end;
        if (end > p)
            return line.substr(p, end - p);
    }
    const std::string fileName = elfPath.filename().string();
    return fileName.empty() ? kDefaultBootName : fileName;
}

} // namespace

namespace detail {
std::string ps2Hash(const std::string& bootName, const std::vector<uint8_t>& elf)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char digest[16]{};
    bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_MD5_ALGORITHM, nullptr, 0) >= 0 &&
              BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0 &&
              BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(bootName.data())),
                             static_cast<ULONG>(bootName.size()), 0) >= 0 &&
              (elf.empty() || BCryptHashData(hash, const_cast<PUCHAR>(elf.data()), static_cast<ULONG>(elf.size()), 0) >= 0) &&
              BCryptFinishHash(hash, digest, sizeof(digest), 0) >= 0;
    if (hash)
        BCryptDestroyHash(hash);
    if (algorithm)
        BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!ok)
        return {};
    static const char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(32);
    for (unsigned char byte : digest)
    {
        out.push_back(hex[byte >> 4]);
        out.push_back(hex[byte & 0x0F]);
    }
    return out;
}
} // namespace detail

void initialize(uint8_t* rdram, uint8_t* scratchpad, const std::filesystem::path& elfPath)
{
    if (g_client.load())
        return;
    g_rdram = rdram;
    g_scratchpad = scratchpad;

    g_configPath = resolveConfigPath();
    if (g_configPath.empty())
        return;
    std::error_code ec;
    if (!std::filesystem::exists(g_configPath, ec))
        writeTemplate(g_configPath);
    if (!readFlag(L"enabled", true))
        return;
    const std::string username = toUtf8(readKey(L"username"));
    const std::string token = toUtf8(readKey(L"token"));
    const std::string password = toUtf8(readKey(L"password"));
    if (username.empty() || (token.empty() && password.empty()))
    {
        std::fprintf(stderr, "[cheevos] sem credenciais em %s; RetroAchievements desligado\n",
                     toUtf8(g_configPath.wstring()).c_str());
        return;
    }

    g_gameHash = toUtf8(readKey(L"hash"));
    if (g_gameHash.empty())
    {
        std::ifstream file(elfPath, std::ios::binary);
        std::vector<uint8_t> elf((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (elf.size() < 4u || std::memcmp(elf.data(), "\x7F" "ELF", 4) != 0)
        {
            notify("RetroAchievements desligado", "Nao foi possivel ler o executavel do jogo para calcular o hash.");
            return;
        }
        g_gameHash = detail::ps2Hash(bootNameFor(elfPath), elf);
    }
    std::fprintf(stderr, "[cheevos] hash do jogo: %s\n", g_gameHash.c_str());

    rc_client_t* client = rc_client_create(readMemory, serverCall);
    if (!client)
        return;
    rc_client_enable_logging(client, RC_CLIENT_LOG_LEVEL_WARN, logMessage);
    rc_client_set_event_handler(client, handleEvent);
    rc_client_set_hardcore_enabled(client, readFlag(L"hardcore", false) ? 1 : 0);

    char clause[128]{};
    rc_client_get_user_agent_clause(client, clause, sizeof(clause));
    g_userAgent = L"DisneysExtremeSkateAdventurePort/0.7.0 " + toWide(clause);

    {
        std::lock_guard<std::mutex> lock(g_httpMutex);
        g_httpStopping = false;
    }
    g_httpThread = std::thread(httpWorker);
    g_lastFrameMs.store(nowMs());
    g_client.store(client);

    if (!token.empty())
        rc_client_begin_login_with_token(client, username.c_str(), token.c_str(), onLogin, nullptr);
    else
        rc_client_begin_login_with_password(client, username.c_str(), password.c_str(), onLogin,
                                            reinterpret_cast<void*>(1));
}

void shutdown()
{
    rc_client_t* client = g_client.exchange(nullptr);
    if (!client)
        return;
    {
        std::lock_guard<std::mutex> lock(g_httpMutex);
        g_httpStopping = true;
        g_httpJobs.clear();
    }
    g_httpWake.notify_all();
    if (g_httpThread.joinable())
        g_httpThread.join();
    rc_client_destroy(client);
}

void onVBlank()
{
    if (rc_client_t* client = g_client.load(std::memory_order_acquire))
    {
        rc_client_do_frame(client);
        g_lastFrameMs.store(nowMs(), std::memory_order_relaxed);
    }
}

void hostTick()
{
    rc_client_t* client = g_client.load(std::memory_order_acquire);
    if (!client)
        return;
    const int64_t now = nowMs();
    // Sem vblank ha meio segundo (carregamento, janela parada): rc_client_idle mantem os pings
    // e as tentativas de reenvio. Com vblanks, rc_client_do_frame ja faz esse trabalho.
    if (now - g_lastFrameMs.load(std::memory_order_relaxed) > 500 && now - g_lastIdleMs > 500)
    {
        g_lastIdleMs = now;
        rc_client_idle(client);
    }
}

std::vector<Notification> drainNotifications()
{
    std::lock_guard<std::mutex> lock(g_notifyMutex);
    std::vector<Notification> out(std::make_move_iterator(g_notifications.begin()),
                                  std::make_move_iterator(g_notifications.end()));
    g_notifications.clear();
    return out;
}

} // namespace DisneyCheevos
