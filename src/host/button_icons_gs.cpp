#include "button_icons_gs.h"

#include "button_icons.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/gs/gs_upload_hook.h"

#include <algorithm>
#include <cstdio>
#include <mutex>
#include <vector>

namespace DisneyIcons {
namespace {

constexpr uint8_t kPsmT8 = 0x13u;

struct Upload {
    uint32_t dbp, dbw, x, y;
    int style;
};

std::mutex g_mutex;               // nunca segurado durante uma chamada ao GS
std::vector<Upload> g_uploads;    // onde o atlas esta na VRAM
std::vector<uint8_t> g_pending;   // o jogo pode mandar a imagem em pedacos
Upload g_pendingAt{};

// Chamado pelo GS (ja com o lock dele) depois de cada pedaco de imagem. Devolve o atlas que deve ficar no lugar.
const uint8_t* onImage(const GSBitBltBuf& blit, const GSTrxPos& pos, const GSTrxReg& reg, const uint8_t* data,
                       uint32_t size)
{
    if (blit.dpsm != kPsmT8 || reg.rrw != kAtlasWidth || reg.rrh != kAtlasHeight || !atlas(Style::PlayStation))
        return nullptr;
    std::lock_guard<std::mutex> lock(g_mutex);
    const Upload at{blit.dbp, blit.dbw, pos.dsax, pos.dsay, 0};
    const uint8_t* image = data;
    if (size < kAtlasBytes) {
        if (at.dbp != g_pendingAt.dbp || at.x != g_pendingAt.x || at.y != g_pendingAt.y) g_pending.clear();
        g_pendingAt = at;
        g_pending.insert(g_pending.end(), data, data + size);
        if (g_pending.size() < kAtlasBytes) return nullptr;
        image = g_pending.data();
    }
    const int incoming = markedStyle(image + kMarkerOffset);
    g_pending.clear();

    const auto same = std::find_if(g_uploads.begin(), g_uploads.end(), [&at](const Upload& u) {
        return u.dbp == at.dbp && u.x == at.x && u.y == at.y;
    });
    if (incoming < 0) {  // outra textura ocupou o lugar
        if (same != g_uploads.end()) g_uploads.erase(same);
        return nullptr;
    }
    const int wanted = static_cast<int>(currentStyle());
    if (same != g_uploads.end()) same->style = wanted;
    else g_uploads.push_back({at.dbp, at.dbw, at.x, at.y, wanted});
    return incoming == wanted ? nullptr : atlas(static_cast<Style>(wanted));
}

} // namespace

void attachToGs()
{
    if (enabled()) gsSetImageUploadHook(&onImage);
}

void refreshGs(GS& gs)
{
    const Style style = currentStyle();
    std::vector<Upload> stale;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        for (const Upload& u : g_uploads)
            if (u.style != static_cast<int>(style)) stale.push_back(u);
    }
    for (const Upload& u : stale) {
        uint8_t marker[kMarkerBytes];
        for (uint32_t i = 0; i < kMarkerBytes; ++i)
            marker[i] = static_cast<uint8_t>(gs.ReadVram(kPsmT8, u.dbp, u.dbw, u.x + i, u.y + kMarkerOffset / kAtlasWidth));
        if (markedStyle(marker) < 0) {  // a VRAM ja foi reaproveitada: nao escrever por cima
            std::lock_guard<std::mutex> lock(g_mutex);
            std::erase_if(g_uploads, [&u](const Upload& o) { return o.dbp == u.dbp && o.x == u.x && o.y == u.y; });
            continue;
        }
        const uint64_t blit = (static_cast<uint64_t>(u.dbp) << 32) | (static_cast<uint64_t>(u.dbw) << 48) |
                              (static_cast<uint64_t>(kPsmT8) << 56);
        const uint64_t pos = (static_cast<uint64_t>(u.x) << 32) | (static_cast<uint64_t>(u.y) << 48);
        const uint64_t reg = static_cast<uint64_t>(kAtlasWidth) | (static_cast<uint64_t>(kAtlasHeight) << 32);
        gs.uploadImageNative(blit, pos, reg, 0, atlas(style), static_cast<uint32_t>(kAtlasBytes));
        std::fprintf(stderr, "[botoes] icones: %s\n",
                     style == Style::Keyboard ? "teclado" : style == Style::Xbox ? "Xbox" : "PlayStation");
    }
}

} // namespace DisneyIcons
