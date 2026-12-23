// macOS counterpart of src/platform/windows/retroachievements.cpp: same rcheevos flow, with libcurl for
// HTTP, CommonCrypto for MD5 and a UTF-8 INI file written by the Mac launcher.
#include "../../host/retroachievements.h"
#include "support_paths.h"

#define COMMON_DIGEST_FOR_OPENSSL
#include <CommonCrypto/CommonDigest.h>
#include <curl/curl.h>
#include <strings.h>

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

void notify(std::string title, std::string detail = {}, float seconds = 5.0f,
            NotificationSound sound = NotificationSound::None)
{
    std::fprintf(stderr, "[cheevos] %s%s%s\n", title.c_str(), detail.empty() ? "" : " - ", detail.c_str());
    std::lock_guard<std::mutex> lock(g_notifyMutex);
    if (g_notifications.size() >= 32u)
        g_notifications.pop_front();
    g_notifications.push_back(Notification{std::move(title), std::move(detail), seconds, sound});
}

// ---------------------------------------------------------------------------
// Configuration: [RetroAchievements] section of a UTF-8 INI.

std::filesystem::path resolveConfigPath()
{
    if (const char* overridePath = std::getenv("DISNEY_RA_CONFIG"); overridePath && *overridePath)
        return std::filesystem::path(overridePath);
    return disneyMacUserDir() / "retroachievements.ini";
}

std::string trimmed(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t\r");
    return first == std::string::npos ? std::string() : text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

std::string readKey(const std::string& key, const std::string& fallback = {})
{
    std::ifstream file(g_configPath);
    for (std::string line; std::getline(file, line);)
    {
        const size_t equals = line.find('=');
        if (equals != std::string::npos && trimmed(line.substr(0, equals)) == key)
            return trimmed(line.substr(equals + 1));
    }
    return fallback;
}

void writeKey(const std::string& key, const std::string& value)
{
    std::vector<std::string> lines;
    bool found = false;
    {
        std::ifstream file(g_configPath);
        for (std::string line; std::getline(file, line);)
        {
            const size_t equals = line.find('=');
            if (equals != std::string::npos && trimmed(line.substr(0, equals)) == key)
            {
                line = key + "=" + value;
                found = true;
            }
            lines.push_back(line);
        }
    }
    if (!found)
        lines.push_back(key + "=" + value);
    std::ofstream file(g_configPath, std::ios::trunc);
    for (const std::string& line : lines)
        file << line << '\n';
}

bool readFlag(const std::string& key, bool fallback)
{
    const std::string value = readKey(key, fallback ? "1" : "0");
    return value == "1" || strcasecmp(value.c_str(), "true") == 0 || strcasecmp(value.c_str(), "sim") == 0;
}

// ---------------------------------------------------------------------------
// HTTP: one queue served by a thread with libcurl.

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
std::atomic<bool> g_httpStopping{false};
std::string g_userAgent;

size_t appendBody(char* data, size_t size, size_t count, void* out)
{
    static_cast<std::string*>(out)->append(data, size * count);
    return size * count;
}

int abortWhenStopping(void*, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return g_httpStopping.load() ? 1 : 0;
}

// HTTP status, or a negative RC_API_SERVER_RESPONSE_* on network failure.
int performRequest(const HttpJob& job, std::string& body)
{
    CURL* curl = curl_easy_init();
    if (!curl)
    {
        body = "curl_easy_init falhou";
        return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
    }
    curl_slist* headers = nullptr;
    curl_easy_setopt(curl, CURLOPT_URL, job.url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, g_userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 40L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendBody);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, abortWhenStopping);
    if (!job.postData.empty())
    {
        const std::string type = "Content-Type: " +
            (job.contentType.empty() ? std::string("application/x-www-form-urlencoded") : job.contentType);
        headers = curl_slist_append(headers, type.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(job.postData.size()));
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, job.postData.data());
    }
    body.clear();
    const CURLcode result = curl_easy_perform(curl);
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    if (result != CURLE_OK)
    {
        body = "sem conexao com o servidor";
        return RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR;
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
                   std::string(a->description ? a->description : "") + " (" + pointsText(a->points) + ")", 6.0f,
                   NotificationSound::AchievementUnlocked);
        break;
    case RC_CLIENT_EVENT_GAME_COMPLETED:
    {
        const rc_client_game_t* game = rc_client_get_game_info(client);
        notify(rc_client_get_hardcore_enabled(client) ? "Jogo dominado!" : "Jogo concluido!",
               game && game->title ? game->title : "", 8.0f, NotificationSound::GameCompleted);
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

void RC_CCONV onLogin(int result, const char* errorMessage, rc_client_t* client, void*)
{
    if (result != RC_OK)
    {
        if (result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN)
        {
            // O token salvo pelo launcher deixou de valer: limpa para o launcher mostrar a conta
            // como desconectada e pedir o login de novo.
            writeKey("token", "");
            notify("RetroAchievements: sessao expirada", "Entre de novo pelo quadro Conquistas do launcher.", 8.0f);
            return;
        }
        notify("RetroAchievements: falha no login", errorMessage ? errorMessage : rc_error_str(result), 8.0f);
        return;
    }

    const rc_client_user_t* user = rc_client_get_user_info(client);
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
        if (strncasecmp(line.c_str() + p, "cdrom0:", 7) == 0)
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
    unsigned char digest[16]{};
    MD5_CTX context;
    MD5_Init(&context);
    MD5_Update(&context, bootName.data(), static_cast<CC_LONG>(bootName.size()));
    if (!elf.empty())
        MD5_Update(&context, elf.data(), static_cast<CC_LONG>(elf.size()));
    MD5_Final(digest, &context);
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
    // A conta e conectada pelo launcher, que grava so usuario e token (nunca a senha). Sem
    // arquivo ou sem token o jogo roda normalmente, sem conquistas.
    std::error_code ec;
    if (!std::filesystem::exists(g_configPath, ec) || !readFlag("enabled", true))
    {
        std::fprintf(stderr, "[cheevos] nenhuma conta conectada pelo launcher; RetroAchievements desligado\n");
        return;
    }
    const std::string username = readKey("username");
    const std::string token = readKey("token");
    if (username.empty() || token.empty())
    {
        std::fprintf(stderr, "[cheevos] sem token em %s; RetroAchievements desligado\n",
                     g_configPath.c_str());
        return;
    }

    g_gameHash = readKey("hash");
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
    rc_client_set_hardcore_enabled(client, readFlag("hardcore", false) ? 1 : 0);

    char clause[128]{};
    rc_client_get_user_agent_clause(client, clause, sizeof(clause));
    curl_global_init(CURL_GLOBAL_DEFAULT);
    g_userAgent = std::string("DisneysExtremeSkateAdventurePort/0.7.0 ") + clause;

    {
        std::lock_guard<std::mutex> lock(g_httpMutex);
        g_httpStopping = false;
    }
    g_httpThread = std::thread(httpWorker);
    g_lastFrameMs.store(nowMs());
    g_client.store(client);

    rc_client_begin_login_with_token(client, username.c_str(), token.c_str(), onLogin, nullptr);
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
