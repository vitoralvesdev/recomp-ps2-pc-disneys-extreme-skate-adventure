#pragma once

#include "common.h"

namespace ds::ra {

// RetroAchievements account shared with the runtime (src/host/retroachievements.cpp). The
// launcher is the only place that sees the password: it exchanges it for an API token on the
// RetroAchievements server and stores only the user name and the token.
struct Account {
    std::wstring username;
    std::wstring token;
    bool hardcore = false;

    bool connected() const { return !username.empty() && !token.empty(); }
};

// %LOCALAPPDATA%\HighSky\DisneysExtremeSkateAdventure\retroachievements.ini, or DISNEY_RA_CONFIG.
fs::path configPath();

Account loadAccount(const fs::path& path);
// Writes username, token and hardcore; an empty token disconnects. Any legacy "password" key is
// removed.
bool saveAccount(const fs::path& path, const Account& account, std::wstring& error);

// application/x-www-form-urlencoded body of the RetroAchievements login2 request.
std::string loginRequestBody(std::wstring_view username, std::wstring_view password);
// Fills account.username/token from a login2 JSON answer; error is a Portuguese message.
bool parseLoginResponse(std::string_view body, Account& account, std::wstring& error);
// Blocking HTTPS call (timeouts of 15 s); call it outside the UI thread.
bool login(std::wstring_view username, std::wstring_view password, Account& account,
           std::wstring& error);

constexpr wchar_t kSiteUrl[] = L"https://retroachievements.org/";
constexpr wchar_t kGameUrl[] = L"https://retroachievements.org/game/20532";

} // namespace ds::ra
